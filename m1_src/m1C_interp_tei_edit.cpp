/**
 * @file m1C_interp_tei_edit.cpp
 * @brief Rich text editor for TEI texts (TEI_Container::get_edit_widget() and its machinery)
 *
 * The TEI sub-tree under a TEI_Container is mapped onto a QTextDocument displayed in a QTextEdit:
 *
 * - <div>                         --> QTextFrame (the root div itself uses the document's root frame)
 * - <p>, <quote>, <head>, <l>, ...  --> one or more QTextBlock (several when a block-level element such
 *                                     as a <list> or a <cit> interrupts the paragraph -- "continuation" blocks)
 * - <list>/<item>                 --> QTextList
 * - <table>/<row>/<cell>          --> QTextTable
 * - <figure>                      --> image (QTextImageFormat) + caption block
 * - leaf chunks                   --> runs of characters (one or more QTextFragment)
 * - <note>                        --> a single atomic inline object drawn as "[n]" (TEI_NoteMarkerHandler);
 *                                     clicking it opens a pop-up editor for the note's own content
 *
 * Back-links to the graph:
 * - blocks: TEI_BlockData (QTextBlockUserData) holding the ItemID of the owning block-level node
 * - characters: custom QTextCharFormat properties (TEIEdit::PropKind / PropItemId / PropField). As two
 *   different chunks never have identical formats, Qt never merges them into a single fragment
 * - frames: PropItemId property of the QTextFrameFormat
 *
 * ItemIDs are stored (not Interp pointers), so that the Interp cache can be invalidated freely.
 *
 * Phase 1 editing model: only the text of existing leaf chunks and the PCTLF/PCTRT separators between
 * chunks can be edited; the structure is locked (no Enter, no deletion across block or chunk boundaries,
 * no deletion of a whole chunk, plain-text paste only, no drag and drop). Saving walks the document,
 * regroups the text by chunk ID and only writes what changed. A structural integrity check (block count,
 * synthetic characters) guards against anything that slipped through the key filtering.
 */
#include "m1C_interp.h"
#include "m1C_interp_aichat_widgets.h"
#include "m1B_gemini.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1B_store.h"

#include <QTextDocument>
#include <QTextCursor>
#include <QTextBlock>
#include <QTextFrame>
#include <QTextTable>
#include <QTextList>
#include <QTextObjectInterface>
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QDialog>
#include <QEventLoop>
#include <QSettings>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QMenu>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QInputMethodEvent>
#include <QMimeData>
#include <QScrollBar>
#include <QImage>
#include <QUrl>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QToolButton>
#include <QTimer>
#include <QPointer>
#include <QIcon>
#include "m1A_constants.h"
#include "m1D_tree_display.h"
#include "m1D_main_window.h"
#include <QPlainTextEdit>
#include <QTextBrowser>
#include <QTabWidget>
#include <QFontDatabase>
#include <QMap>
#include <QSet>
#include <QRegularExpression>
#include <algorithm>
#include "m1B_archive.h"
#include "m1C_tei_interface.h"
#include <QLineEdit>
#include <QListWidget>

namespace M1MidPlane{

namespace TEIEdit{
    /// custom QTextFormat properties
    enum Property{
        PropKind = QTextFormat::UserProperty + 1,   ///< Kind (int)
        PropItemId,                                 ///< ItemID of the chunk (text, separator), note (marker) or div (frame)
        PropField,                                  ///< SeparatorField (separators only)
        PropNoteN,                                  ///< note number (note markers only)
        PropInCit,                                  ///< (block format) inside a <cit> --> <quote> without bottom margin
        PropBoxChain                                ///< (char format) enclosing inline chunks, outermost first:
                                                    ///< "id:tag;id:tag;..." -- used for the chunk underlines
    };
    /// what a run of characters is
    enum Kind{
        KindNone = 0,       ///< not part of the TEI content (e.g. empty padding blocks around frames)
        KindText = 1,       ///< text of a leaf chunk -- editable
        KindSeparator = 2,  ///< PCTLF / PCTRT field of a chunk -- editable
        KindSynthetic = 3   ///< added for display only (quotation marks, note markers, images) -- locked
    };
    enum SeparatorField{ SepLeading = 0, SepTrailing = 1 };

    const int NoteObjectType = QTextFormat::UserObject + 1;

    /// tags of the container chunks whose label is "[tag] joined text" (recomputed when their text changes)
    const QSet<QString> g_relabel_tags{"name", "term", "title", "q", "bibl", "cit"};
}

/** --------------------------------------------------------------- TEI_BlockData ---------------------------------
 * @brief back-link from a QTextBlock to the block-level graph node it belongs to
 */
class TEI_BlockData : public QTextBlockUserData{
public:
    TEI_BlockData(M1Env::ItemID p_owner, bool p_continuation) : m_owner(p_owner), m_continuation(p_continuation){}
    M1Env::ItemID m_owner;      ///< <p>, <quote>, <item>, <cell>, <head>, <l>, ...
    bool m_continuation;        ///< true if not the first block of its owner (e.g. paragraph text resumed after a <list>)
};

/** --------------------------------------------------------------- TEI_DocBuilder ---------------------------------
 * @brief builds the QTextDocument from a TEI sub-tree. Driven by the TEI_*::buildTextDoc() overrides
 *
 * Blocks are opened lazily: a block-level node only pushes an "owner" and the block is created when
 * the first piece of inline content arrives (or at the end, if the node produced no block at all).
 */
class TEI_DocBuilder{
public:
    struct TextRecord{
        QString m_original;
        QList<M1Env::ItemID> m_ancestors;   ///< enclosing chunks whose label must be recomputed if this text changes
    };
    typedef QPair<M1Env::ItemID, int> SepKey;

    TEI_DocBuilder(QTextDocument* p_doc) : m_doc(p_doc), m_cursor(p_doc){}

    void build(TEI_Container* p_root){
        m_root = p_root;
        m_style_stack.append(QTextCharFormat());
        beginBlockOwner(p_root->myself(), QTextBlockFormat());
        buildNode(p_root);
        endBlockOwner();
        m_block_count = m_doc->blockCount();
    }
    bool isRoot(const Interp* p_interp) const {return p_interp == m_root;}

    // ------------------------------- tree traversal
    /// recursion entry point for every node (guards against cycles: see the heading remark in buildContent())
    void buildNode(TEI_Container* p_node){
        M1Env::ItemID l_id = p_node->myself()->item_id();
        if(m_path.contains(l_id)) return;
        m_path.insert(l_id);
        p_node->buildTextDoc(*this);
        m_path.remove(l_id);
    }

    /// heading + descendants, joined with their PCTLF/PCTRT separators (same logic as TEI_Container::baseText())
    void buildChildren(TEI_Container* p_container){
        std::shared_ptr<Interp> l_heading = p_container->headingInterp();
        if(l_heading != nullptr && !m_path.contains(l_heading->myself()->item_id()))
            if(TEI_Container* l_hc = dynamic_cast<TEI_Container*>(l_heading.get())) buildNode(l_hc);

        bool l_first = true;
        for(const auto& l_child : p_container->descendants()){
            // highlights and other non-TEI descendants are not part of the editable text
            TEI_Container* l_tei = dynamic_cast<TEI_Container*>(l_child.get());
            if(l_tei == nullptr) continue;
            TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_tei);
            bool l_inline = l_chunk != nullptr && !l_chunk->isBlockLevel();
            M1Store::Item_lv2* l_item = l_tei->myself();

            // a leading space before a block makes no sense --> not displayed (and therefore left untouched)
            // first child: only shown when not empty (opening bracket(s) glued to it, e.g. "(<name>X</name>)")
            QString l_pctlf = l_item->getField(M1Env::PCTLF_SIID);
            if(l_inline && (!l_first || l_pctlf.length() > 0)) insertSeparator(l_item, TEIEdit::SepLeading, l_pctlf);
            buildNode(l_tei);
            insertSeparator(l_item, TEIEdit::SepTrailing, l_item->getField(M1Env::PCTRT_SIID));
            l_first = false;
        }
    }

    /// children if any, otherwise the node's own label (leaf chunk). Same fallback as TEI_Container::baseText()
    void buildContent(TEI_Container* p_node){
        // NB: TEI_Container::initialize() assigns m_heading from *any* edge leading to a <head> chunk,
        // including the BLNGS edge from a chunk inside a <head> back to it --> a heading already on the
        // current path is not a real heading
        std::shared_ptr<Interp> l_heading = p_node->headingInterp();
        bool l_has_heading = l_heading != nullptr && !m_path.contains(l_heading->myself()->item_id());
        if(p_node->descendants().empty() && !l_has_heading){
            if(dynamic_cast<TEI_ChunkInterp*>(p_node) != nullptr)
                insertChunkText(p_node->myself(), p_node->myself()->text());
        }
        else buildChildren(p_node);
    }

    // ------------------------------- block-level structure
    void beginBlockOwner(M1Store::Item_lv2* p_owner, const QTextBlockFormat& p_fmt, const QTextCharFormat& p_style = QTextCharFormat()){
        QTextBlockFormat l_fmt = m_owner_stack.isEmpty() ? QTextBlockFormat() : m_owner_stack.last().m_fmt;
        l_fmt.merge(p_fmt);
        m_owner_stack.append(OwnerLevel{p_owner->item_id(), l_fmt, false, m_blocks_created});
        pushStyle(p_style);
        m_inline_open = false;
    }
    /// block format of the current owner (inherited by the next beginBlockOwner())
    const QTextBlockFormat& ownerFormat() const {return m_owner_stack.last().m_fmt;}
    void endBlockOwner(){
        // a node that produced no block at all still gets an (empty) one, so that it is visible
        if(m_blocks_created == m_owner_stack.last().m_blocks_at_start) openBlock();
        popStyle();
        m_owner_stack.removeLast();
        m_inline_open = false;
    }

    void beginFrame(M1Store::Item_lv2* p_owner){
        QTextFrameFormat l_ff;
        l_ff.setBorder(1);
        l_ff.setBorderBrush(QColor(200, 200, 200));
        l_ff.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        l_ff.setPadding(6);
        l_ff.setTopMargin(4);
        l_ff.setBottomMargin(4);
        l_ff.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_owner->item_id()));
        m_frame_stack.append(m_cursor.currentFrame());
        m_cursor.insertFrame(l_ff);
        m_fresh_block = true;
        m_inline_open = false;
    }
    void endFrame(){
        // the document is always built by appending --> the end of the parent frame is just after this one
        m_cursor = m_frame_stack.takeLast()->lastCursorPosition();
        m_fresh_block = true;
        m_inline_open = false;
    }

    void buildTable(M1Store::Item_lv2* p_table, const QList<TEI_Container*>& p_rows){
        int l_cols = 0;
        QList<QList<TEI_Container*>> l_cells;
        for(TEI_Container* l_row : p_rows){
            QList<TEI_Container*> l_row_cells;
            for(const auto& l_d : l_row->descendants())
                if(TEI_CellInterp* l_cell = dynamic_cast<TEI_CellInterp*>(l_d.get())) l_row_cells.append(l_cell);
            l_cols = std::max(l_cols, (int)l_row_cells.size());
            l_cells.append(l_row_cells);
        }
        if(l_cells.isEmpty() || l_cols == 0) return;

        QTextTableFormat l_tf;
        l_tf.setBorder(1);
        l_tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        l_tf.setBorderCollapse(true);
        l_tf.setCellPadding(4);
        l_tf.setCellSpacing(0);
        if(p_table != nullptr) l_tf.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_table->item_id()));

        QTextFrame* l_parent = m_cursor.currentFrame();
        QTextTable* l_table = m_cursor.insertTable(l_cells.size(), l_cols, l_tf);
        for(int r = 0; r < l_cells.size(); r++)
            for(int c = 0; c < l_cells[r].size(); c++){
                m_cursor = l_table->cellAt(r, c).firstCursorPosition();
                m_fresh_block = true;
                m_inline_open = false;
                buildNode(l_cells[r][c]);
            }
        m_cursor = l_parent->lastCursorPosition();
        m_fresh_block = true;
        m_inline_open = false;
    }

    void beginList(M1Store::Item_lv2* p_list, QTextListFormat::Style p_style){
        QTextListFormat l_lf;
        l_lf.setStyle(p_style);
        l_lf.setIndent(m_list_stack.size() + 1);
        l_lf.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_list->item_id()));
        m_list_stack.append(ListLevel{nullptr, l_lf});
    }
    void endList(){ m_list_stack.removeLast(); m_pending_list_item = false; }
    /// the next block opened becomes a bullet of the current list
    void markListItem(){ m_pending_list_item = true; }

    // ------------------------------- inline content
    void pushStyle(const QTextCharFormat& p_delta){
        QTextCharFormat l_fmt = m_style_stack.isEmpty() ? QTextCharFormat() : m_style_stack.last();
        l_fmt.merge(p_delta);
        m_style_stack.append(l_fmt);
    }
    void popStyle(){ m_style_stack.removeLast(); }
    /// PropBoxChain of the current style (enclosing inline chunks)
    QString boxChain() const { return m_style_stack.isEmpty() ? QString() : m_style_stack.last().stringProperty(TEIEdit::PropBoxChain); }
    void pushAncestor(M1Env::ItemID p_id){ m_ancestor_stack.append(p_id); }
    void popAncestor(){ m_ancestor_stack.removeLast(); }

    /// inside an <eg> (preformatted block): line breaks of the chunk texts are kept (see insertChunkText())
    void beginPreserveLines(){ m_preserve_lines++; }
    void endPreserveLines(){ m_preserve_lines--; }

    void insertChunkText(M1Store::Item_lv2* p_chunk, const QString& p_text){
        ensureInline();
        QTextCharFormat l_fmt = m_style_stack.last();
        l_fmt.setProperty(TEIEdit::PropKind, TEIEdit::KindText);
        l_fmt.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_chunk->item_id()));
        // <eg>: '\n' shown as a line separator (soft break, same block) --> the block structure is unchanged;
        // turned back into '\n' by saveToGraphInternal()
        m_cursor.insertText(m_preserve_lines > 0 ? QString(p_text).replace('\n', QChar::LineSeparator) : p_text, l_fmt);
        m_text_records.insert(p_chunk->item_id(), TextRecord{p_text, m_ancestor_stack});
    }
    void insertSeparator(M1Store::Item_lv2* p_chunk, TEIEdit::SeparatorField p_field, const QString& p_value){
        if(p_value.isEmpty()) return;
        ensureInline();
        QTextCharFormat l_fmt = m_style_stack.last();
        l_fmt.setProperty(TEIEdit::PropKind, TEIEdit::KindSeparator);
        l_fmt.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_chunk->item_id()));
        l_fmt.setProperty(TEIEdit::PropField, p_field);
        m_cursor.insertText(p_value, l_fmt);
        m_sep_records.insert(SepKey(p_chunk->item_id(), p_field), p_value);
    }
    void insertSynthetic(const QString& p_text){
        ensureInline();
        QTextCharFormat l_fmt = m_style_stack.last();
        l_fmt.setProperty(TEIEdit::PropKind, TEIEdit::KindSynthetic);
        m_cursor.insertText(p_text, l_fmt);
        m_synthetic_len += p_text.length();
    }
    void insertNoteMarker(M1Store::Item_lv2* p_note, const QString& p_n){
        ensureInline();
        QTextCharFormat l_fmt = m_style_stack.last();
        l_fmt.setObjectType(TEIEdit::NoteObjectType);
        l_fmt.setProperty(TEIEdit::PropKind, TEIEdit::KindSynthetic);
        l_fmt.setProperty(TEIEdit::PropItemId, QVariant::fromValue(p_note->item_id()));
        l_fmt.setProperty(TEIEdit::PropNoteN, p_n);
        m_cursor.insertText(QString(QChar::ObjectReplacementCharacter), l_fmt);
        m_synthetic_len += 1;
    }
    void insertImage(const QString& p_path){
        QImage l_img(p_path);
        if(l_img.isNull()){
            insertSynthetic(QString("[image not found: %1]").arg(p_path));
            return;
        }
        if(l_img.width() > 600) l_img = l_img.scaledToWidth(600, Qt::SmoothTransformation);
        m_doc->addResource(QTextDocument::ImageResource, QUrl(p_path), l_img);
        ensureInline();
        QTextImageFormat l_fmt;
        l_fmt.setName(p_path);
        l_fmt.setWidth(l_img.width());
        l_fmt.setHeight(l_img.height());
        l_fmt.setProperty(TEIEdit::PropKind, TEIEdit::KindSynthetic);
        m_cursor.insertImage(l_fmt);
        m_synthetic_len += 1;
    }

    // ------------------------------- results
    QMap<M1Env::ItemID, TextRecord> m_text_records;
    QMap<SepKey, QString> m_sep_records;
    int m_synthetic_len = 0;
    int m_preserve_lines = 0;           ///< > 0: inside an <eg> (see insertChunkText())
    int m_block_count = 0;

private:
    struct OwnerLevel{
        M1Env::ItemID m_id;
        QTextBlockFormat m_fmt;
        bool m_has_block;
        int m_blocks_at_start;
    };
    struct ListLevel{
        QTextList* m_list;
        QTextListFormat m_fmt;
    };

    void ensureInline(){ if(!m_inline_open) openBlock(); }
    void openBlock(){
        OwnerLevel& l_top = m_owner_stack.last();
        QTextBlockFormat l_fmt = l_top.m_fmt;
        // continuation blocks inside a list item are aligned with the item text
        if(!m_list_stack.isEmpty() && !m_pending_list_item) l_fmt.setIndent(m_list_stack.size());
        // extra line spacing (always on), for readability
        l_fmt.setLineHeight(160, QTextBlockFormat::ProportionalHeight);

        if(m_fresh_block) m_cursor.setBlockFormat(l_fmt);
        else m_cursor.insertBlock(l_fmt, QTextCharFormat());
        m_cursor.block().setUserData(new TEI_BlockData(l_top.m_id, l_top.m_has_block));
        l_top.m_has_block = true;

        if(m_pending_list_item && !m_list_stack.isEmpty()){
            ListLevel& l_list = m_list_stack.last();
            if(l_list.m_list == nullptr) l_list.m_list = m_cursor.createList(l_list.m_fmt);
            else l_list.m_list->add(m_cursor.block());
            m_pending_list_item = false;
        }
        m_blocks_created++;
        m_fresh_block = false;
        m_inline_open = true;
    }

    QTextDocument* m_doc;
    QTextCursor m_cursor;
    TEI_Container* m_root = nullptr;

    bool m_fresh_block = true;      ///< the block under the cursor is empty and unclaimed (can be adopted)
    bool m_inline_open = false;     ///< the block under the cursor accepts inline content of the current owner
    bool m_pending_list_item = false;
    int m_blocks_created = 0;

    QList<OwnerLevel> m_owner_stack;
    QList<QTextCharFormat> m_style_stack;
    QList<ListLevel> m_list_stack;
    QList<QTextFrame*> m_frame_stack;
    QList<M1Env::ItemID> m_ancestor_stack;
    QSet<M1Env::ItemID> m_path;
};

/** --------------------------------------------------------------- TEI_NoteMarkerHandler ---------------------------------
 * @brief draws the note marker inline object as a small blue "[n]"
 */
class TEI_NoteMarkerHandler : public QObject, public QTextObjectInterface{
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)
public:
    TEI_NoteMarkerHandler(QObject* p_parent) : QObject(p_parent){}

    QSizeF intrinsicSize(QTextDocument* p_doc, int, const QTextFormat& p_format) override{
        QFontMetricsF l_fm(font(p_doc, p_format));
        return QSizeF(l_fm.horizontalAdvance(label(p_format)) + 2, l_fm.height());
    }
    void drawObject(QPainter* p_painter, const QRectF& p_rect, QTextDocument* p_doc, int, const QTextFormat& p_format) override{
        p_painter->save();
        p_painter->setFont(font(p_doc, p_format));
        p_painter->setPen(QColor(0, 0, 200));
        p_painter->drawText(p_rect, Qt::AlignLeft | Qt::AlignTop, label(p_format));
        p_painter->restore();
    }
private:
    static QString label(const QTextFormat& p_format){
        QString l_n = p_format.property(TEIEdit::PropNoteN).toString();
        return QString("[%1]").arg(l_n.isEmpty() ? "note" : l_n);
    }
    /// format font completed by the document's default font (which carries the editor font size)
    static QFont font(QTextDocument* p_doc, const QTextFormat& p_format){
        QFont l_font = p_format.toCharFormat().font().resolve(p_doc->defaultFont());
        l_font.setItalic(false);
        if(l_font.pointSizeF() > 0) l_font.setPointSizeF(l_font.pointSizeF() * 0.8);
        return l_font;
    }
};

/** --------------------------------------------------------------- TEI_TextEdit ---------------------------------
 * @brief QTextEdit restricted to phase 1 editing (text of existing chunks and separators only)
 */
class TEI_TextEdit : public QTextEdit{
    Q_OBJECT
public:
    TEI_TextEdit(M1Store::Item_lv2* p_root, QWidget* p_parent) : QTextEdit(p_parent), m_root_item(p_root){
        setAcceptDrops(false);
        setTabChangesFocus(true);
        setOverwriteMode(false);
        viewport()->setMouseTracking(true);

        // black on white whatever the UI style/theme: palette for plain styles, style sheet for
        // styles that ignore the palette (or when an application-wide style sheet is in use)
        QPalette l_pal = palette();
        for(QPalette::ColorGroup l_group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}){
            l_pal.setColor(l_group, QPalette::Base, Qt::white);
            l_pal.setColor(l_group, QPalette::Text, Qt::black);
            l_pal.setColor(l_group, QPalette::Window, Qt::white);
            l_pal.setColor(l_group, QPalette::WindowText, Qt::black);
        }
        setPalette(l_pal);
        viewport()->setPalette(l_pal);
        viewport()->setAutoFillBackground(true);
        setStyleSheet("QTextEdit { background-color: white; color: black; }");

        m_note_handler = new TEI_NoteMarkerHandler(this);
        m_ui_font_size = document()->defaultFont().pointSizeF();
        applyFontSize(M1Store::StorageStatic::teiEditorFontSize());
        rebuild();
        // "Chunks" / "Terms/Names" options: the extra selections follow the edits (new text inherits the chunk format)
        connect(document(), &QTextDocument::contentsChanged, this, [this](){ if(m_show_chunks || !m_show_names_terms) updateExtraSelections(); });
    }

public slots:
    /// display font size in points (0 = UI default). Editor setting only: nothing is stored in the text
    void applyFontSize(int p_size){
        QFont l_font = document()->defaultFont();
        if(p_size > 0) l_font.setPointSize(p_size);
        else if(m_ui_font_size > 0) l_font.setPointSizeF(m_ui_font_size);
        document()->setDefaultFont(l_font);
    }

    /// (re)builds the document from the graph, discarding unsaved changes
    void rebuild(){
        std::shared_ptr<Interp> l_interp = Interp::getInterp(m_root_item);
        TEI_Container* l_root = dynamic_cast<TEI_Container*>(l_interp.get());
        if(l_root == nullptr) return;
        m_root = l_interp;

        QTextDocument* l_doc = document();
        l_doc->setUndoRedoEnabled(false);
        l_doc->clear();
        l_doc->documentLayout()->registerHandler(TEIEdit::NoteObjectType, m_note_handler);
        TEI_DocBuilder l_builder(l_doc);
        l_builder.build(l_root);
        m_text_records = l_builder.m_text_records;
        m_sep_records = l_builder.m_sep_records;
        m_synthetic_len = l_builder.m_synthetic_len;
        m_block_count = l_builder.m_block_count;
        l_doc->setUndoRedoEnabled(true);
        l_doc->setModified(false);
        moveCursor(QTextCursor::Start);
    }

    /// "Chunks" option: colored underline of the inline chunks (display only, the document itself is not changed)
    void setShowChunks(bool p_show){
        if(p_show == m_show_chunks) return;
        m_show_chunks = p_show;
        updateExtraSelections();
    }

    /// "Terms/Names" option: pink / purple backgrounds of the <name> / <term> chunks (display only, the document itself is not changed)
    void setShowNamesTerms(bool p_show){
        if(p_show == m_show_names_terms) return;
        m_show_names_terms = p_show;
        updateExtraSelections();
    }

    /**
     * @brief "New <quote>" / "New <hi>" toolbar buttons: turns the selected text into an inline <q> / <hi> chunk
     * (structural edit, phase 2). p_tag: "q" or "hi"
     *
     * - pending text edits are saved first (the document must match the graph for the selection to be mapped onto it)
     * - the selection (trimmed of surrounding whitespace) must lie within one block and start / end in chunk text.
     *   Its two ends are mapped to leaf chunks S and E, and to the children cS / cE of their lowest common
     *   ancestor P (cS == S / cE == E when the leaf is a direct child of P). A nested end (cS != S) must cover
     *   the whole of cS (no partial <title>, <hi>, ...)
     * - the leaves cut by the selection are split; the new chunk is inserted in P after cS and the covered
     *   children of P are moved under it (their old OWNS edges are deleted -- EDGE_DEAD)
     * - separators: the leading space / trailing punctuation around the selection end up on the <q> chunk
     *   (or on the split-off pieces outside it), never inside
     */
    void newQuote(){ newInlineChunk("q"); }
    void newHi(){ newInlineChunk("hi"); }
    /// "Add name" / "Add term": same as newQuote() / newHi(), plus a key (NMTMK) linking the new chunk to a lexicon entry
    /// of the work (see nameTermDialog())
    void newName(){ newInlineChunk("name"); }
    void newTerm(){ newInlineChunk("term"); }

    void newInlineChunk(const QString& p_tag){
        const QString l_title = p_tag == "q" ? QString("New <quote>") : QString("New <%1>").arg(p_tag);
        const bool l_name_term = p_tag == "name" || p_tag == "term";
        // 1) pending edits: saved silently (no graphUpdated: the refresh it triggers would replace this editor
        // and switch to the HTML tab -- structureChanged below refreshes the tree instead)
        if(document()->isModified()){
            if(!saveToGraphInternal(false)) return;
            m_refresh_pending = false;
        }

        // 2) selection
        QTextCursor l_cur = textCursor();
        int l_s = l_cur.selectionStart(), l_e = l_cur.selectionEnd();
        auto l_is_space = [this](int p_pos){ return document()->characterAt(p_pos).isSpace(); };
        while(l_s < l_e && l_is_space(l_s)) l_s++;
        while(l_e > l_s && l_is_space(l_e - 1)) l_e--;
        if(l_s >= l_e){
            QMessageBox::information(this, l_title, QString("Select the text to be turned into a <%1> first.").arg(p_tag));
            return;
        }
        if(document()->findBlock(l_s) != document()->findBlock(l_e - 1)){
            QMessageBox::warning(this, l_title, "The selection must not extend over several paragraphs / blocks.");
            return;
        }
        QTextCharFormat l_fs = charAt(l_s), l_fe = charAt(l_e - 1);
        if(l_fs.intProperty(TEIEdit::PropKind) != TEIEdit::KindText || l_fe.intProperty(TEIEdit::PropKind) != TEIEdit::KindText){
            QMessageBox::warning(this, l_title, "The selection must start and end within the text of a chunk\n"
                                                 "(not on punctuation / spacing between chunks, quotation marks, note markers, ...).");
            return;
        }
        M1Store::Item_lv2* l_S = M1Store::Item_lv2::getExisting(l_fs.property(TEIEdit::PropItemId).toULongLong());
        M1Store::Item_lv2* l_E = M1Store::Item_lv2::getExisting(l_fe.property(TEIEdit::PropItemId).toULongLong());
        // offsets of the selection ends within the texts of S and E
        int l_a = l_s - chunkTextStart(l_s);
        int l_b = l_e - chunkTextStart(l_e - 1);
        QString l_tS = l_S->text(), l_tE = l_E->text();
        if(l_a > l_tS.length() || l_b > l_tE.length()){
            QMessageBox::warning(this, l_title, "Internal error: the text displayed does not match the database. Use Revert and try again.");
            return;
        }

        // 3) lowest common ancestor P and its children cS / cE leading to S / E
        QList<M1Store::Item_lv2*> l_path_S = ancestorPath(l_S), l_path_E = ancestorPath(l_E);
        M1Store::Item_lv2* l_P = nullptr;
        M1Store::Item_lv2* l_cS = nullptr;
        M1Store::Item_lv2* l_cE = nullptr;
        if(l_S == l_E){
            l_cS = l_cE = l_S;
            l_P = l_path_S.size() > 1 ? l_path_S[1] : nullptr;
        }
        else{
            for(int i = 1; i < l_path_S.size() && l_P == nullptr; i++){
                int j = l_path_E.indexOf(l_path_S[i]);
                if(j > 0){
                    l_P = l_path_S[i];
                    l_cS = l_path_S[i - 1];
                    l_cE = l_path_E[j - 1];
                }
            }
        }
        TEI_Container* l_P_interp = l_P == nullptr ? nullptr : dynamic_cast<TEI_Container*>(Interp::getInterp(l_P).get());
        if(l_P_interp == nullptr){
            QMessageBox::warning(this, l_title, "Could not find the element containing the selection.");
            return;
        }
        // 3b) "Add name" / "Add term" on a selection containing an existing <name>/<term> (a child of P at either end of the
        // selection or between them): that element is extended to the whole selection, without the dialog (see extendNameTerm())
        if(l_name_term){
            QList<M1Store::Item_lv2*> l_found;      // <name>/<term> children of P from cS to cE
            bool l_nested = false;                  // <name>/<term> deeper inside the other children
            bool l_in = false;
            for(const auto& l_child : l_P_interp->descendants()){
                M1Store::Item_lv2* l_item = l_child->myself();
                if(l_item == l_cS) l_in = true;
                if(l_in)
                    if(TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_child.get())){
                        if(l_chunk->chunkTag() == "name" || l_chunk->chunkTag() == "term") l_found.append(l_item);
                        else if(containsNameTerm(l_chunk)) l_nested = true;
                    }
                if(l_item == l_cE) break;
            }
            if(l_found.size() > 1 || (l_found.size() == 1 && l_nested)){
                QMessageBox::warning(this, l_title, "The selection contains several <name>/<term> elements: none of them can be extended to it.");
                return;
            }
            if(l_found.isEmpty() && l_nested){
                QMessageBox::warning(this, l_title, "The selection contains a <name>/<term> inside another element (<hi>, <q>, ...):\n"
                                                     "it cannot be extended to the selection.");
                return;
            }
            if(l_found.size() == 1){
                extendNameTerm(l_title, l_found.first(), l_P, l_P_interp, l_S, l_E, l_cS, l_cE, l_a, l_b);
                return;
            }
        }
        if(l_cS != l_S && !(l_a == 0 && firstLeaf(l_cS) == l_S)){
            QMessageBox::warning(this, l_title, QString("The selection starts inside %1 but does not cover all of it.").arg(tagOf(l_cS)));
            return;
        }
        if(l_cE != l_E && !(l_b == l_tE.length() && lastLeaf(l_cE) == l_E)){
            QMessageBox::warning(this, l_title, QString("The selection ends inside %1 but does not cover all of it.").arg(tagOf(l_cE)));
            return;
        }
        // children of P from cS to cE: all inline chunks
        QList<M1Store::Item_lv2*> l_covered;
        bool l_in = false;
        for(const auto& l_child : l_P_interp->descendants()){
            M1Store::Item_lv2* l_item = l_child->myself();
            if(l_item == l_cS) l_in = true;
            if(l_in){
                TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_child.get());
                if(l_chunk != nullptr){
                    if(l_chunk->isBlockLevel()){
                        QMessageBox::warning(this, l_title, QString("The selection cannot contain a block element (%1).").arg(tagOf(l_item)));
                        return;
                    }
                    l_covered.append(l_item);
                }
            }
            if(l_item == l_cE) break;
        }
        if(l_covered.isEmpty() || l_covered.first() != l_cS || l_covered.last() != l_cE){
            QMessageBox::warning(this, l_title, "Could not map the selection onto the text structure.");
            return;
        }

        // 4) language / rendering (+ key and type for <name> / <term>)
        const QString l_preview_text = M1Store::StorageStatic::maxLengthChop(document()->toPlainText().mid(l_s, l_e - l_s), 200);
        QString l_lang_code, l_rend_value;
        NameTermChoice l_nt;
        M1Store::Item_lv2* l_work = nullptr;
        if(l_name_term){
            l_work = M1MidPlane::TEIInterface::workOf(l_P);
            if(l_work == nullptr){
                QMessageBox::warning(this, l_title, "This text does not belong to a work: no lexicon to hold the key.");
                return;
            }
            if(!nameTermDialog(p_tag, l_title, l_preview_text, l_work, l_nt)) return;
            l_lang_code = l_nt.m_lang;
            l_rend_value = l_nt.m_rend;
        }
        else if(!quoteHiDialog(l_title, l_preview_text, l_lang_code, l_rend_value)) return;

        // 4b) new person or organization key added to the lexicon: its node (shared by all the works) if it exists, else its
        // description by Gemini (TEI <person> / <org>, read as a <listPerson> / <listOrg> entry of an import). Before any graph change
        M1Store::Item_lv2* l_entity = nullptr;
        M1MidPlane::OrgTEI l_org_data;
        bool l_create_org = false;
        M1MidPlane::PersonTEI l_person_data;
        bool l_create_person = false;
        if(l_name_term && l_nt.m_new_key && l_nt.m_add_to_lexicon && M1MidPlane::TEIInterface::isPersonCategory(l_nt.m_category)){
            l_entity = M1MidPlane::TEIInterface::existingPerson(l_nt.m_key);
            if(l_entity == nullptr){
                QString l_answer, l_error;
                const QString l_passage = document()->findBlock(l_s).text().replace(QChar::LineSeparator, ' ').simplified();
                if(askGeminiPerson(l_nt.m_key, l_nt.m_category, document()->toPlainText().mid(l_s, l_e - l_s).simplified(),
                                   l_passage, QString(l_work->text()), l_answer, l_error))
                    l_create_person = M1MidPlane::TEIInterface::parsePersonTei(l_nt.m_key, l_answer, l_person_data, l_error);
                if(!l_create_person){
                    QMessageBox::StandardButton l_choice = QMessageBox::question(this, l_title,
                        QString("No Person description could be obtained for [%1]:\n%2\n\n"
                                "Create the lexicon entry without a Person node?").arg(l_nt.m_key).arg(l_error),
                        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
                    if(l_choice != QMessageBox::Yes) return;
                }
            }
        }
        else if(l_name_term && l_nt.m_new_key && l_nt.m_add_to_lexicon && l_nt.m_category == M1MidPlane::TEIInterface::orgCategory()){
            l_entity = M1MidPlane::TEIInterface::existingOrg(l_nt.m_key);
            if(l_entity == nullptr){
                const QString l_name = document()->toPlainText().mid(l_s, l_e - l_s).simplified();
                QString l_answer, l_error;
                const QString l_passage = document()->findBlock(l_s).text().replace(QChar::LineSeparator, ' ').simplified();
                if(!askGeminiOrg(l_nt.m_key, l_name, l_passage, QString(l_work->text()), l_answer, l_error) ||
                   !M1MidPlane::TEIInterface::parseOrgTei(l_nt.m_key, l_answer, l_org_data, l_error)){
                    if(QMessageBox::question(this, l_title,
                           QString("No description could be obtained for [%1]:\n%2\n\n"
                                   "Create its organization node with its name only?").arg(l_nt.m_key).arg(l_error),
                           QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
                    l_org_data = M1MidPlane::OrgTEI();
                    l_org_data.m_names.append(M1MidPlane::OrgNameTEI{l_name, QString(), QString()});
                }
                l_create_org = true;
            }
        }

        // 5) graph changes
        {
            M1Store::Transaction l_archive_tx(QString("New <%1>").arg(p_tag));

            M1Store::Item_lv2* l_q = newChunk(QString("[%1]").arg(p_tag), p_tag);
            if(l_lang_code.length() > 0) l_q->setFieldEdge(l_lang_code, M1Env::TEI_LANG_ATTR_SIID);
            if(l_rend_value.length() > 0) l_q->setFieldEdge(l_rend_value, M1Env::TEI_REND_ATTR_SIID);
            if(l_name_term){
                if(p_tag == "name") l_q->setFieldEdge(l_nt.m_category, M1Env::TEI_TYPE_ATTR_SIID);
                l_q->setFieldEdge(l_nt.m_key, M1Env::TEI_NAME_TERM_KEY_SIID);
            }
            wrapSelection(l_P, l_q, l_S, l_E, l_cS, l_cE, l_a, l_b, l_tS, l_tE, l_covered);

            // structure caches, then the "[q] joined text" label
            l_P_interp->resetStructure();
            if(TEI_Container* l_q_interp = dynamic_cast<TEI_Container*>(Interp::getInterp(l_q).get())){
                l_q_interp->resetStructure();
                const QString l_joined = joinedText(l_q_interp);
                l_q->setText_lv1(QString("[%1] %2").arg(p_tag).arg(l_joined));
                // occurrence of the lexicon entry of the key (created if new)
                if(l_name_term && l_nt.m_add_to_lexicon){
                    if(l_create_person) l_entity = M1MidPlane::TEIInterface::createPerson(l_nt.m_key, l_person_data);
                    if(l_create_org) l_entity = M1MidPlane::TEIInterface::createOrg(l_nt.m_key, l_org_data);
                    M1MidPlane::TEIInterface::addLexiconOccurrence(l_work, l_q, l_nt.m_key, l_nt.m_category, l_lang_code, l_joined, l_entity);
                }
            }
            qCDebug(g_cat_tmp_spotlight).noquote() << "TEI edit, new <" + p_tag + ">:" << l_q->dbgShort() << "in" << l_P->dbgShort();
        }

        // 6) refresh
        rebuild();
        emit structureChanged();
    }

    /// true if a <name>/<term> chunk is found among the descendants of p_container (at any depth)
    static bool containsNameTerm(TEI_Container* p_container){
        for(const auto& l_child : p_container->descendants())
            if(TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_child.get()))
                if(l_chunk->chunkTag() == "name" || l_chunk->chunkTag() == "term" || containsNameTerm(l_chunk)) return true;
        return false;
    }

    /**
     * @brief "Add name" / "Add term" on a selection containing an existing <name>/<term> N: N is extended to cover the union
     * of the selection and of its own text. No dialog: N keeps its key, @type, @xml:lang, @rend and lexicon occurrence
     *
     * N is a child of P (the lowest common ancestor of the selection ends) and either one of the ends (the selection then
     * starts / ends inside it) or between them. N is unwrapped (its children go to P in its place, its separators to its
     * first / last child), then the whole span is wrapped again in N itself by wrapSelection(), as a new inline chunk would be.
     * N's label becomes "[tag] joined text" and the label of its lexicon entry, if any, is updated if the text is longer
     * (TEIInterface::updateEntryLabel(): not for person entries, whose label is made of the Person's names)
     *
     * Parameters: as computed by newInlineChunk() (steps 2 and 3)
     */
    void extendNameTerm(const QString& p_title, M1Store::Item_lv2* l_N, M1Store::Item_lv2* l_P, TEI_Container* l_P_interp,
                        M1Store::Item_lv2* l_S, M1Store::Item_lv2* l_E, M1Store::Item_lv2* l_cS, M1Store::Item_lv2* l_cE, int l_a, int l_b){
        const QString l_tag = l_N->getField(M1Env::TEI_TAG_NAME_SIID);
        std::shared_ptr<Interp> l_N_shared = Interp::getInterp(l_N);
        TEI_Container* l_N_interp = dynamic_cast<TEI_Container*>(l_N_shared.get());
        if(l_N_interp == nullptr) return;
        if(l_cS == l_N && l_cE == l_N){
            QMessageBox::information(this, p_title, QString("The selection is already within this <%1>.").arg(l_tag));
            return;
        }
        QList<M1Store::Item_lv2*> l_kids;
        for(const auto& l_child : l_N_interp->descendants())
            if(dynamic_cast<TEI_ChunkInterp*>(l_child.get()) != nullptr) l_kids.append(l_child->myself());
        if(l_kids.isEmpty()){
            QMessageBox::warning(this, p_title, QString("This <%1> has no sub-chunks (imported in an old format): it cannot be extended.").arg(l_tag));
            return;
        }

        // union with N: an end of the selection inside N moves to the corresponding end of N
        if(l_cS == l_N){ l_S = firstLeaf(l_N); l_a = 0; }
        if(l_cE == l_N){ l_E = lastLeaf(l_N); l_b = QString(l_E->text()).length(); }
        const QString l_tS = l_S->text(), l_tE = l_E->text();
        if(l_cS != l_N && l_cS != l_S && !(l_a == 0 && firstLeaf(l_cS) == l_S)){
            QMessageBox::warning(this, p_title, QString("The selection starts inside %1 but does not cover all of it.").arg(tagOf(l_cS)));
            return;
        }
        if(l_cE != l_N && l_cE != l_E && !(l_b == l_tE.length() && lastLeaf(l_cE) == l_E)){
            QMessageBox::warning(this, p_title, QString("The selection ends inside %1 but does not cover all of it.").arg(tagOf(l_cE)));
            return;
        }
        bool l_in = false;
        for(const auto& l_child : l_P_interp->descendants()){
            M1Store::Item_lv2* l_item = l_child->myself();
            if(l_item == l_cS) l_in = true;
            if(l_in)
                if(TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_child.get()); l_chunk != nullptr && l_chunk->isBlockLevel()){
                    QMessageBox::warning(this, p_title, QString("The selection cannot contain a block element (%1).").arg(tagOf(l_item)));
                    return;
                }
            if(l_item == l_cE) break;
        }

        {
            M1Store::Transaction l_archive_tx(QString("Extend <%1>").arg(l_tag));
            // 1) unwrap N: its children go to P in its place (old OWNS edges deleted -- EDGE_DEAD), N's separators to its first / last child
            M1Store::Item_lv2* l_N_edge = owningEdge(l_N);
            const QString l_N_pctlf = l_N->getField(M1Env::PCTLF_SIID);
            const QString l_N_pctrt = l_N->getField(M1Env::PCTRT_SIID);
            M1Store::Item_lv2* l_prev = l_N_edge;
            for(M1Store::Item_lv2* l_kid : l_kids){
                M1Store::Item_lv2* l_old_edge = owningEdge(l_kid);
                if(l_old_edge != nullptr) l_old_edge->deleteEdge();
                l_prev = l_P->linkTo(l_kid, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_specified, M1Store::InsertionPoint::at_top, l_prev);
            }
            if(l_kids.first()->getField(M1Env::PCTLF_SIID).isEmpty()) setOrClearField(l_kids.first(), M1Env::PCTLF_SIID, l_N_pctlf);
            setOrClearField(l_kids.last(), M1Env::PCTRT_SIID, l_kids.last()->getField(M1Env::PCTRT_SIID) + l_N_pctrt);
            setOrClearField(l_N, M1Env::PCTLF_SIID, "");
            setOrClearField(l_N, M1Env::PCTRT_SIID, "");
            if(l_N_edge != nullptr) l_N_edge->deleteEdge();
            l_P_interp->resetStructure();
            l_N_interp->resetStructure();

            // 2) the whole span, from the start of the selection or of N to the end of the selection or of N, wrapped in N again
            if(l_cS == l_N) l_cS = l_kids.first();
            if(l_cE == l_N) l_cE = l_kids.last();
            QList<M1Store::Item_lv2*> l_covered;
            l_in = false;
            for(const auto& l_child : l_P_interp->descendants()){
                M1Store::Item_lv2* l_item = l_child->myself();
                if(l_item == l_cS) l_in = true;
                if(l_in && dynamic_cast<TEI_ChunkInterp*>(l_child.get()) != nullptr) l_covered.append(l_item);
                if(l_item == l_cE) break;
            }
            wrapSelection(l_P, l_N, l_S, l_E, l_cS, l_cE, l_a, l_b, l_tS, l_tE, l_covered);

            // 3) labels: N, then its lexicon entry (if the text is longer)
            l_P_interp->resetStructure();
            l_N_interp->resetStructure();
            const QString l_joined = joinedText(l_N_interp);
            l_N->setText_lv1(QString("[%1] %2").arg(l_tag, l_joined));
            if(M1Store::Item_lv2* l_entry = TEI_ChunkInterp::lexiconEntryOf(l_N))
                M1MidPlane::TEIInterface::updateEntryLabel(l_entry, l_joined);
            qCDebug(g_cat_tmp_spotlight).noquote() << "TEI edit, <" + l_tag + "> extended:" << l_N->dbgShort() << "in" << l_P->dbgShort();
        }
        rebuild();
        emit structureChanged();
    }

    /**
     * @brief graph part of newInlineChunk() / extendNameTerm(): puts the selection under p_q, inserted in P just below cS
     *
     * The children of P from cS to cE (p_covered) are moved under p_q; the leaves cut by the selection (S at offset p_a,
     * E at offset p_b) are split, the parts outside the selection staying in P; separators (PCTLF/PCTRT) go to p_q or to the
     * split-off pieces outside it, never inside. Must be called within a Transaction; structure caches are not reset here
     */
    void wrapSelection(M1Store::Item_lv2* l_P, M1Store::Item_lv2* l_q, M1Store::Item_lv2* l_S, M1Store::Item_lv2* l_E,
                       M1Store::Item_lv2* l_cS, M1Store::Item_lv2* l_cE, int l_a, int l_b, QString l_tS, QString l_tE,
                       const QList<M1Store::Item_lv2*>& l_covered){
        static const QRegularExpression l_re_lead_ws(R"(^\s+)");
        static const QRegularExpression l_re_trail_ws(R"(\s+$)");

        // nothing but whitespace before / after the selection in S / E: no split, the whitespace is dropped
        bool l_dropped_lead_ws = false;
        if(l_cS == l_S && l_a > 0 && l_tS.left(l_a).trimmed().isEmpty()){
            l_tS = l_tS.mid(l_a);
            if(l_S == l_E){ l_b -= l_a; l_tE = l_tS; }
            l_a = 0;
            l_S->setText_lv1(l_tS);
            l_dropped_lead_ws = true;
        }
        if(l_cE == l_E && l_b < l_tE.length() && l_tE.mid(l_b).trimmed().isEmpty()){
            l_tE = l_tE.left(l_b);
            if(l_S == l_E) l_tS = l_tE;
            l_E->setText_lv1(l_tE);
        }
        const bool l_start_split = l_cS == l_S && l_a > 0;
        const bool l_end_split = l_cE == l_E && l_b < l_tE.length();

        // the new chunk, inserted in P just below cS
        M1Store::Item_lv2* l_edge_cS = owningEdge(l_cS);
        l_P->linkTo(l_q, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_specified, M1Store::InsertionPoint::at_top, l_edge_cS);

        QString l_q_pctlf, l_q_pctrt;
        QList<M1Store::Item_lv2*> l_to_move = l_covered;
        M1Store::Item_lv2* l_first_inside = nullptr;    // new chunk holding the selected part of S (start split)
        QString l_after_pctrt;                          // S == E, split at both ends: S's trailing punctuation

        if(l_start_split){
            // S stays in P with the text before the selection, the selected part goes into a new chunk inside <q>
            QString l_before = l_tS.left(l_a);
            if(l_before.contains(l_re_trail_ws)) l_q_pctlf = " ";
            l_before.remove(l_re_trail_ws);
            QString l_inside = l_S == l_E ? l_tS.mid(l_a, l_b - l_a) : l_tS.mid(l_a);
            l_first_inside = newChunk(l_inside, "Characters");
            l_q->linkTo(l_first_inside, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            l_S->setText_lv1(l_before);
            // S's trailing punctuation follows the end of its original text
            QString l_S_pctrt = l_S->getField(M1Env::PCTRT_SIID);
            setOrClearField(l_S, M1Env::PCTRT_SIID, "");
            if(l_S != l_E) setOrClearField(l_first_inside, M1Env::PCTRT_SIID, l_S_pctrt);
            else if(!l_end_split) l_q_pctrt = l_S_pctrt;
            else l_after_pctrt = l_S_pctrt;
            l_to_move.removeFirst();
        }
        else{
            l_q_pctlf = l_cS->getField(M1Env::PCTLF_SIID);
            if(l_q_pctlf.isEmpty() && l_dropped_lead_ws) l_q_pctlf = " ";
            setOrClearField(l_cS, M1Env::PCTLF_SIID, "");
        }

        M1Store::Item_lv2* l_after = nullptr;
        if(l_end_split){
            // the text after the selection goes into a new chunk placed after <q> in P
            QString l_after_text = l_tE.mid(l_b);
            bool l_ws = l_after_text.contains(l_re_lead_ws);
            l_after_text.remove(l_re_lead_ws);
            l_after = newChunk(l_after_text, "Characters");
            M1Store::Item_lv2* l_edge_q = owningEdge(l_q);
            l_P->linkTo(l_after, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_specified, M1Store::InsertionPoint::at_top, l_edge_q);
            if(l_ws) l_after->setFieldEdge(" ", M1Env::PCTLF_SIID);
            if(l_start_split && l_S == l_E)
                setOrClearField(l_after, M1Env::PCTRT_SIID, l_after_pctrt);
            else{
                setOrClearField(l_after, M1Env::PCTRT_SIID, l_E->getField(M1Env::PCTRT_SIID));
                setOrClearField(l_E, M1Env::PCTRT_SIID, "");
                l_E->setText_lv1(l_tE.left(l_b));
            }
        }
        else if(!(l_start_split && l_S == l_E)){
            l_q_pctrt = l_cE->getField(M1Env::PCTRT_SIID);
            setOrClearField(l_cE, M1Env::PCTRT_SIID, "");
        }

        // covered children of P --> under <q> (after the split-off first part, if any)
        for(M1Store::Item_lv2* l_item : l_to_move){
            M1Store::Item_lv2* l_old_edge = owningEdge(l_item);
            if(l_old_edge != nullptr) l_old_edge->deleteEdge();
            l_q->linkTo(l_item, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        }

        setOrClearField(l_q, M1Env::PCTLF_SIID, l_q_pctlf);
        setOrClearField(l_q, M1Env::PCTRT_SIID, l_q_pctrt);
    }

    /// writes changed chunk texts / separators to the graph. Returns false if nothing could be saved
    bool saveToGraph(){ return saveToGraphInternal(true); }

    /// see saveToGraph(). p_notify: emit graphUpdated() if something changed
    bool saveToGraphInternal(bool p_notify){
        M1Store::Transaction l_archive_tx("TEI editor save");
        QMap<M1Env::ItemID, QString> l_texts;
        QMap<TEI_DocBuilder::SepKey, QString> l_seps;
        int l_synthetic_len = 0;
        for(QTextBlock l_block = document()->begin(); l_block.isValid(); l_block = l_block.next())
            for(QTextBlock::iterator l_it = l_block.begin(); !l_it.atEnd(); ++l_it){
                QTextFragment l_frag = l_it.fragment();
                if(!l_frag.isValid()) continue;
                QTextCharFormat l_fmt = l_frag.charFormat();
                M1Env::ItemID l_id = l_fmt.property(TEIEdit::PropItemId).toULongLong();
                switch(l_fmt.intProperty(TEIEdit::PropKind)){
                // line separators (soft breaks: <eg> line breaks, Shift+Enter) are stored as '\n'
                case TEIEdit::KindText: l_texts[l_id] += QString(l_frag.text()).replace(QChar::LineSeparator, '\n'); break;
                case TEIEdit::KindSeparator: l_seps[TEI_DocBuilder::SepKey(l_id, l_fmt.intProperty(TEIEdit::PropField))] += l_frag.text(); break;
                case TEIEdit::KindSynthetic: l_synthetic_len += l_frag.length(); break;
                default: break;
                }
            }

        if(document()->blockCount() != m_block_count || l_synthetic_len != m_synthetic_len){
            QMessageBox::warning(this, "TEI editor",
                                 "The structure of the text has been altered (this should not happen in this editor).\n"
                                 "Nothing was saved. Use Revert to reload the text from the database.");
            return false;
        }

        bool l_changed = false;
        QSet<M1Env::ItemID> l_relabel;
        for(auto l_it = m_text_records.begin(); l_it != m_text_records.end(); ++l_it){
            QString l_new = l_texts.value(l_it.key());
            if(l_new == l_it.value().m_original) continue;
            M1Store::Item_lv2* l_chunk = M1Store::Item_lv2::getExisting(l_it.key());
            qCDebug(g_cat_tmp_spotlight).noquote() << "TEI edit, chunk text:" << l_chunk->dbgShort() << "-->" << l_new;
            l_chunk->setText_lv1(l_new);
            l_it.value().m_original = l_new;
            for(M1Env::ItemID l_anc : l_it.value().m_ancestors) l_relabel.insert(l_anc);
            l_changed = true;
        }
        for(auto l_it = m_sep_records.begin(); l_it != m_sep_records.end(); ++l_it){
            QString l_new = l_seps.value(l_it.key());
            if(l_new == l_it.value()) continue;
            M1Store::Item_lv2* l_chunk = M1Store::Item_lv2::getExisting(l_it.key().first);
            M1Env::SpecialItemID l_field = l_it.key().second == TEIEdit::SepLeading ? M1Env::PCTLF_SIID : M1Env::PCTRT_SIID;
            qCDebug(g_cat_tmp_spotlight).noquote() << "TEI edit, separator:" << l_chunk->dbgShort() << l_it.key().second << "-->" << l_new;
            setOrClearField(l_chunk, l_field, l_new);
            l_it.value() = l_new;
            l_changed = true;
        }
        // "[tag] joined text" labels of the enclosing <name>, <term>, <title>, <q>, <bibl>, <cit>
        for(M1Env::ItemID l_id : l_relabel){
            M1Store::Item_lv2* l_item = M1Store::Item_lv2::getExisting(l_id);
            TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(Interp::getInterp(l_item).get());
            if(l_chunk == nullptr) continue;
            QString l_label = QString("[%1] %2").arg(l_chunk->chunkTag()).arg(joinedText(l_chunk));
            if(l_label != l_item->text()) l_item->setText_lv1(l_label);
        }

        document()->setModified(false);
        if(p_notify && (l_changed || m_refresh_pending)){
            m_refresh_pending = false;
            emit graphUpdated();
        }
        return true;
    }

signals:
    /// the graph was modified (tree display and HTML view must be refreshed)
    void graphUpdated();
    /// the structure of the graph was modified (nodes added / moved) --> the tree display must be rebuilt
    void structureChanged();

private slots:
    /// a note was saved from the pop-up editor. Refreshing now would replace this editor (and lose
    /// unsaved edits) --> deferred until this editor's own save if it has pending changes
    void noteSaved(){
        if(document()->isModified()) m_refresh_pending = true;
        else emit graphUpdated();
    }

protected:
    void keyPressEvent(QKeyEvent* p_event) override{
        if(p_event->key() == Qt::Key_Return || p_event->key() == Qt::Key_Enter || p_event->key() == Qt::Key_Insert) return;

        if(p_event->matches(QKeySequence::Cut)){
            QTextCursor l_cur = textCursor();
            if(l_cur.hasSelection() && analyzeRange(l_cur.selectionStart(), l_cur.selectionEnd(), false).m_ok){
                copy();
                l_cur.removeSelectedText();
            }
            return;
        }

        QTextCursor::MoveOperation l_move = QTextCursor::NoMove;
        bool l_whole_line = false;
        if(p_event->matches(QKeySequence::Delete)) l_move = QTextCursor::NextCharacter;
        else if(p_event->matches(QKeySequence::DeleteEndOfWord)) l_move = QTextCursor::NextWord;
        else if(p_event->matches(QKeySequence::DeleteStartOfWord)) l_move = QTextCursor::PreviousWord;
        else if(p_event->matches(QKeySequence::DeleteEndOfLine)) l_move = QTextCursor::EndOfBlock;
        else if(p_event->matches(QKeySequence::DeleteCompleteLine)) l_whole_line = true;
        else if(p_event->matches(QKeySequence::Backspace) || p_event->key() == Qt::Key_Backspace) l_move = QTextCursor::PreviousCharacter;
        if(l_move != QTextCursor::NoMove || l_whole_line){
            QTextCursor l_cur = textCursor();
            if(!l_cur.hasSelection()){
                if(l_whole_line){
                    l_cur.movePosition(QTextCursor::StartOfBlock);
                    l_cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                }
                else l_cur.movePosition(l_move, QTextCursor::KeepAnchor);
            }
            if(l_cur.hasSelection() && analyzeRange(l_cur.selectionStart(), l_cur.selectionEnd(), false).m_ok)
                l_cur.removeSelectedText();
            return;
        }

        QString l_text = p_event->text();
        if(!l_text.isEmpty() && std::all_of(l_text.begin(), l_text.end(), [](QChar c){ return c.isPrint(); })){
            insertChecked(l_text);
            return;
        }
        // navigation, copy, paste (--> insertFromMimeData()), undo/redo, select all, ...
        QTextEdit::keyPressEvent(p_event);
    }

    void inputMethodEvent(QInputMethodEvent* p_event) override{
        if(p_event->commitString().isEmpty()){
            QTextEdit::inputMethodEvent(p_event);
            return;
        }
        insertChecked(p_event->commitString());
        QInputMethodEvent l_preedit_only(p_event->preeditString(), p_event->attributes());
        QTextEdit::inputMethodEvent(&l_preedit_only);
    }

    bool canInsertFromMimeData(const QMimeData* p_source) const override{ return p_source->hasText(); }
    void insertFromMimeData(const QMimeData* p_source) override{
        if(p_source->hasText()) insertChecked(p_source->text());
    }

    void contextMenuEvent(QContextMenuEvent* p_event) override{
        QMenu l_menu(this);
        l_menu.addAction("Undo", this, &QTextEdit::undo)->setEnabled(document()->isUndoAvailable());
        l_menu.addAction("Redo", this, &QTextEdit::redo)->setEnabled(document()->isRedoAvailable());
        l_menu.addSeparator();
        l_menu.addAction("Copy", this, &QTextEdit::copy)->setEnabled(textCursor().hasSelection());
        l_menu.addAction("Paste", this, &QTextEdit::paste);
        l_menu.addSeparator();
        l_menu.addAction("Select All", this, &QTextEdit::selectAll);
        l_menu.addSeparator();
        M1Env::ItemID l_id = nodeAt(p_event->pos());
        // one entry per node from the one under the mouse up to the root of this editor
        QMenu* l_debug_menu = l_menu.addMenu("Debug Print");
        M1Store::Item_lv2* l_node = l_id == M1Store::G_VOID_ITEM_ID ? nullptr : M1Store::Item_lv2::getExisting(l_id);
        for(int l_guard = 0; l_node != nullptr && l_guard < 64; l_guard++){
            M1Env::ItemID l_node_id = l_node->item_id();
            l_debug_menu->addAction(debugMenuLabel(l_node), this, [this, l_node_id](){ debugPrint(l_node_id); });
            if(l_node == m_root_item) break;
            M1Store::Item_lv2* l_owns = owningEdge(l_node);
            l_node = l_owns == nullptr ? nullptr : l_owns->getOrigin_lv2();
        }
        l_debug_menu->setEnabled(!l_debug_menu->isEmpty());
        l_menu.exec(p_event->globalPos());
    }

    void mousePressEvent(QMouseEvent* p_event) override{
        if(p_event->button() == Qt::LeftButton){
            M1Env::ItemID l_note = noteAt(p_event->position());
            if(l_note != M1Store::G_VOID_ITEM_ID){
                openNoteEditor(l_note);
                return;
            }
        }
        QTextEdit::mousePressEvent(p_event);
    }
    void mouseMoveEvent(QMouseEvent* p_event) override{
        viewport()->setCursor(noteAt(p_event->position()) != M1Store::G_VOID_ITEM_ID ? Qt::PointingHandCursor : Qt::IBeamCursor);
        QTextEdit::mouseMoveEvent(p_event);
    }

private:
    struct RangeInfo{
        bool m_ok = false;
        bool m_single_chunk = false;        ///< the range lies within the text of a single chunk
        QTextCharFormat m_chunk_fmt;        ///< format of that chunk (if m_single_chunk)
    };

    /**
     * @brief can the characters [p_start, p_end[ be removed?
     *
     * Not if the range crosses a block boundary, touches synthetic text or removes the whole text of a
     * chunk -- except, when p_replacing, if the range is entirely within one chunk (typing over a selection)
     */
    RangeInfo analyzeRange(int p_start, int p_end, bool p_replacing) const{
        RangeInfo l_ret;
        if(p_start >= p_end) return l_ret;
        QTextBlock l_block = document()->findBlock(p_start);
        if(p_end > l_block.position() + l_block.length() - 1) return l_ret;

        QMap<M1Env::ItemID, QPair<int, int>> l_counts;     // chunk --> (total length, removed length)
        QSet<M1Env::ItemID> l_touched;
        bool l_only_text = true;
        for(QTextBlock::iterator l_it = l_block.begin(); !l_it.atEnd(); ++l_it){
            QTextFragment l_frag = l_it.fragment();
            if(!l_frag.isValid()) continue;
            int l_fs = l_frag.position();
            int l_fe = l_fs + l_frag.length();
            int l_overlap = std::max(0, std::min(l_fe, p_end) - std::max(l_fs, p_start));
            QTextCharFormat l_fmt = l_frag.charFormat();
            int l_kind = l_fmt.intProperty(TEIEdit::PropKind);
            if(l_overlap > 0 && (l_kind == TEIEdit::KindSynthetic || l_kind == TEIEdit::KindNone)) return l_ret;
            if(l_kind == TEIEdit::KindText){
                M1Env::ItemID l_id = l_fmt.property(TEIEdit::PropItemId).toULongLong();
                l_counts[l_id].first += l_frag.length();
                l_counts[l_id].second += l_overlap;
                if(l_overlap > 0){
                    l_touched.insert(l_id);
                    l_ret.m_chunk_fmt = l_fmt;
                }
            }
            else if(l_overlap > 0) l_only_text = false;
        }
        l_ret.m_single_chunk = l_only_text && l_touched.size() == 1;
        for(const auto& l_count : l_counts)
            if(l_count.second == l_count.first && !(p_replacing && l_ret.m_single_chunk)) return l_ret;
        l_ret.m_ok = true;
        return l_ret;
    }

    /**
     * @brief graph node under p_pos (viewport coordinates): the chunk (text or separator) or note marker
     * under the mouse, otherwise the block-level node owning the block. G_VOID_ITEM_ID if none
     */
    M1Env::ItemID nodeAt(const QPoint& p_pos) const{
        int l_p = cursorForPosition(p_pos).position();
        // the cursor position is a boundary between two characters --> try the one after, then the one before
        for(int l_q : {l_p, l_p - 1}){
            if(l_q < 0) continue;
            QTextCharFormat l_fmt = charAt(l_q);
            if(l_fmt.hasProperty(TEIEdit::PropItemId)) return l_fmt.property(TEIEdit::PropItemId).toULongLong();
        }
        if(TEI_BlockData* l_data = dynamic_cast<TEI_BlockData*>(document()->findBlock(l_p).userData()))
            return l_data->m_owner;
        return M1Store::G_VOID_ITEM_ID;
    }

    /// language (@xml:lang) choices of the new inline chunk dialogs: (label, code)
    static const QList<QPair<QString, QString>>& langChoices(){
        static const QList<QPair<QString, QString>> ls_langs{
            {"Latin", "la"}, {"Greek", "grc"}, {"Akkadian", "akk"}, {"Sumerian", "sux"}, {"French", "fr"}, {"German", "de"}};
        return ls_langs;
    }
    /// rendering (@rend) choices of the new inline chunk dialogs: (label, value)
    static const QList<QPair<QString, QString>>& rendChoices(){
        static const QList<QPair<QString, QString>> ls_rends{
            {"Normal", "normal"}, {"Italic", "italic"}, {"Underlined", "underline"}, {"Bold", "bold"}};
        return ls_rends;
    }

    /// "New <quote>" / "New <hi>" dialog: language + rendering. false if cancelled
    bool quoteHiDialog(const QString& p_title, const QString& p_preview, QString& p_lang, QString& p_rend){
        QDialog l_dialog(this);
        l_dialog.setWindowTitle(p_title);
        QFormLayout* l_form = new QFormLayout(&l_dialog);
        QLabel* l_preview = new QLabel(&l_dialog);
        l_preview->setTextFormat(Qt::PlainText);
        l_preview->setWordWrap(true);
        l_preview->setText(p_preview);
        l_form->addRow("Text:", l_preview);
        QComboBox* l_lang = new QComboBox(&l_dialog);
        for(const auto& l_p : langChoices()) l_lang->addItem(QString("%1 (%2)").arg(l_p.first).arg(l_p.second), l_p.second);
        l_form->addRow("Language:", l_lang);
        QComboBox* l_rend = new QComboBox(&l_dialog);
        for(const auto& l_p : rendChoices()) l_rend->addItem(l_p.first, l_p.second);
        l_form->addRow("Rendering:", l_rend);
        QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
        l_buttons->addButton("Create", QDialogButtonBox::AcceptRole)->setDefault(true);
        l_form->addRow(l_buttons);
        connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
        connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
        if(l_dialog.exec() != QDialog::Accepted) return false;
        p_lang = l_lang->currentData().toString();
        p_rend = l_rend->currentData().toString();
        return true;
    }

    /**
     * @brief Asks Gemini for the TEI <person> description of a new person key ("Add to Lexicon", see newInlineChunk())
     *
     * Default model of the settings (m1_settings.ini), low thinking level. While the answer is awaited, the AI chat wait pop-up
     * (turning wheel, progress, Cancel) is shown, application-modal.
     * @param p_key the new key
     * @param p_category lexicon category (ruler, scholar, prophet)
     * @param p_name the selected text
     * @param p_passage the paragraph containing it (to identify the person)
     * @param p_work title of the work
     * @param p_answer [out] the answer (raw)
     * @param p_error [out] why there is no answer
     * @return true if an answer was received
     */
    bool askGeminiPerson(const QString& p_key, const QString& p_category, const QString& p_name, const QString& p_passage,
                         const QString& p_work, QString& p_answer, QString& p_error){
        const QString l_folder = M1MidPlane::TEIInterface::lexiconFolderLabelOf(p_category);
        const QString l_system =
            "You are an expert in prosopography and in TEI P5 encoding. You answer with exactly one TEI <person> element "
            "and nothing else: no explanation, no markdown code fence.";
        const QString l_prompt = QString(
            "Give the TEI P5 <person> element describing the person below, as it would appear in the <listPerson> of a TEI header.\n\n"
            "Person: %1\n"
            "Lexicon key: %2\n"
            "Category: %3 (%4)\n"
            "Work: %5\n"
            "Passage of the work where the name occurs: %6\n\n"
            "Rules:\n"
            "- root element: <person xml:id=\"%2\" type=\"%4\">.\n"
            "- first <persName>: the usual name of the person (the one used in English scholarship), broken into its parts, "
            "each part's text directly inside its element: <roleName type=\"honorific\"> (Saint, Rabbi, ...), other <roleName> "
            "for titles (King, Caliph, ...), <forename> (type=\"first\" or \"middle\"), <genName> for a regnal number (\"II\") "
            "or type=\"generational\" (Jr., Sr.), <surname> (type=\"patronymic\" for a patronymic), <addName> with @type "
            "patronymic, toponymic, alias, epithet, cognomen or nickname, <nameLink> for particles (de, of, ibn, ...), "
            "<placeName> inside <addName type=\"toponymic\">. No other elements inside <persName>.\n"
            "- further <persName> elements for other well-attested names: type=\"full\" (full name), type=\"birth\" (birth name), "
            "type=\"regnal\" (regnal name); with @xml:lang (la, grc, akk, sux, ar, he, ...) for names in the original language.\n"
            "- <birth> and <death> with @when (ISO 8601, negative years for BCE, e.g. \"-0685\"), or @notBefore / @notAfter "
            "when uncertain; leave them out if unknown.\n"
            "- no other elements (no <note>, <bibl>, <occupation>, ...).\n"
            "- if you cannot identify the person, answer with a <person> element holding only a <persName> with the name as given.")
            .arg(p_name, p_key, LexiconFolderInterp::categoryLabel(l_folder), p_category, p_work, p_passage);

        return askGemini(p_key, p_name, l_system, l_prompt, p_answer, p_error);
    }

    /**
     * @brief Asks Gemini for the TEI <org> description of a new organization key ("Add to Lexicon", see newInlineChunk()).
     * Parameters and return value: see askGeminiPerson()
     */
    bool askGeminiOrg(const QString& p_key, const QString& p_name, const QString& p_passage, const QString& p_work, QString& p_answer, QString& p_error){
        const QString l_system =
            "You are an expert in history, ethnography and in TEI P5 encoding. You answer with exactly one TEI <org> element "
            "and nothing else: no explanation, no markdown code fence.";
        const QString l_prompt = QString(
            "Give the TEI P5 <org> element describing the organization, people or ethnic group below, as it would appear in the "
            "<listOrg> of a TEI header.\n\n"
            "Name: %1\n"
            "Lexicon key: %2\n"
            "Work: %3\n"
            "Passage of the work where the name occurs: %4\n\n"
            "Rules:\n"
            "- root element: <org xml:id=\"%2\" type=\"...\">, @type being one word: people, polity, dynasty, institution, religion, "
            "sect, order, movement, association, agency, military, faction, alliance, ...\n"
            "- its elements, in this order:\n"
            "- first <orgName>: the usual name (the one used in English scholarship), as plain text.\n"
            "- further <orgName> elements for other well-attested names, with @type (full, short, native, former, ...) and @xml:lang "
            "(la, grc, akk, sux, ar, he, ...) for names in the original language.\n"
            "- <desc>: one sentence.\n"
            "- <location><placeName>...</placeName></location>: seat or homeland, if there is one.\n"
            "- <event type=\"founding\"><desc>...</desc></event> and <event type=\"dissolution\"><desc>...</desc></event>: only the "
            "date as text (\"1119\", \"c. 2334 BCE\"); leave them out if unknown or meaningless.\n"
            "- no other elements (no nested <org>, <note>, <idno>, <bibl>, ...).\n"
            "- if you cannot identify it, answer with an <org> element holding only an <orgName> with the name as given.")
            .arg(p_name, p_key, p_work, p_passage);
        return askGemini(p_key, p_name, l_system, l_prompt, p_answer, p_error);
    }

    /**
     * @brief Sends a one-turn request to Gemini and waits for the answer (see askGeminiPerson())
     */
    bool askGemini(const QString& p_key, const QString& p_name, const QString& p_system, const QString& p_prompt, QString& p_answer, QString& p_error){
        M1Store::GeminiBackend l_backend;
        AIChatWaitPopup l_popup(this);
        l_popup.setWindowTitle(QString("Gemini: %1").arg(p_key));
        l_popup.setWindowModality(Qt::ApplicationModal);
        QEventLoop l_loop;
        bool l_done = false;
        bool l_ok = false;
        connect(&l_backend, &M1Store::GeminiBackend::progress, &l_popup, [&l_popup](int p_chars, qint64 p_tokens){
            l_popup.setStatus(QString("Receiving: %1 characters, %2 tokens (thinking included)").arg(p_chars).arg(p_tokens));
        });
        connect(&l_backend, &M1Store::GeminiBackend::finished, &l_loop, [&](const QString& p_text, const M1Store::GeminiBackend::Usage&){
            p_answer = p_text;
            l_ok = true;
            l_done = true;
            l_loop.quit();
        });
        connect(&l_backend, &M1Store::GeminiBackend::failed, &l_loop, [&](const QString& p_err){
            p_error = QString("Gemini request failed: %1").arg(p_err);
            l_done = true;
            l_loop.quit();
        });
        connect(&l_popup, &AIChatWaitPopup::cancelRequested, &l_backend, &M1Store::GeminiBackend::cancel);
        l_popup.setStatus(QString("Asking Gemini about %1 [%2], waiting...").arg(p_name, p_key));
        l_popup.popUp();
        l_backend.generate(M1Store::GeminiBackend::settings().value("gemini/default_model", "gemini-4-carbon").toString(), "low",
                           p_system, {{"user", p_prompt}});
        // failed() may have been emitted synchronously (no API key, ...)
        if(!l_done) l_loop.exec();
        l_popup.hide();
        qCDebug(g_cat_tmp_spotlight).noquote() << "Gemini answer for" << p_key << ":" << (l_ok ? p_answer : p_error);
        return l_ok;
    }

    /// result of nameTermDialog()
    struct NameTermChoice{
        QString m_key;          ///< NMTMK
        QString m_category;     ///< lexicon category: "term" or the name @type ("place", "deity", ...)
        QString m_lang;         ///< @xml:lang ("" = none)
        QString m_rend;         ///< @rend ("" = none)
        bool m_new_key = false;         ///< "New key" ticked (the key has no lexicon entry yet)
        bool m_add_to_lexicon = true;   ///< "Add to Lexicon" ticked: a lexicon entry is created for a new key
    };

    /**
     * @brief "Add name" / "Add term" dialog: key, type (names only), language, rendering. false if cancelled
     *
     * Keys are unique within the work (all lexicon categories together), not across works.
     * - "New key" ticked: a new key is typed; Create stays disabled while it is empty, not a valid xml:id or already a
     *   key of the work. The type (names) gives the lexicon folder of the new entry. "Add to Lexicon" (ticked by default):
     *   create the lexicon entry of the new key; unticked, the key is only set on the <name>/<term> (no entry, no occurrence)
     * - "New key" not ticked: an existing key of the work is picked in a list (names: entries of the name-xxx folders,
     *   terms: entries of the terms folder) filtered by a search text (partial match on the key or on the entry label).
     *   The type of a name is then that of its entry (folder), shown but not editable
     */
    bool nameTermDialog(const QString& p_tag, const QString& p_title, const QString& p_preview, M1Store::Item_lv2* p_work, NameTermChoice& p_out){
        const bool l_is_name = p_tag == "name";
        const QList<M1MidPlane::TEIInterface::LexiconKey> l_all_keys = M1MidPlane::TEIInterface::lexiconKeys(p_work);
        QSet<QString> l_existing;
        QList<M1MidPlane::TEIInterface::LexiconKey> l_choosable;
        for(const auto& l_k : l_all_keys){
            l_existing.insert(l_k.m_key);
            if((l_k.m_category == "term") != l_is_name) l_choosable.append(l_k);
        }

        QDialog l_dialog(this);
        l_dialog.setWindowTitle(p_title);
        QFormLayout* l_form = new QFormLayout(&l_dialog);
        QLabel* l_preview = new QLabel(&l_dialog);
        l_preview->setTextFormat(Qt::PlainText);
        l_preview->setWordWrap(true);
        l_preview->setText(p_preview);
        l_form->addRow("Text:", l_preview);
        QLabel* l_work_label = new QLabel(&l_dialog);
        l_work_label->setTextFormat(Qt::PlainText);
        l_work_label->setText(QString(p_work->text()));
        l_form->addRow("Work:", l_work_label);

        QCheckBox* l_new_key = new QCheckBox("New key", &l_dialog);
        l_form->addRow(l_new_key);
        QCheckBox* l_add_lexicon = new QCheckBox("Add to Lexicon", &l_dialog);
        l_add_lexicon->setChecked(true);
        l_add_lexicon->setToolTip(l_is_name ?
            "Create a lexicon entry for the new key.\nRulers, scholars and prophets: their Person node is described by Gemini.\nPeoples and organizations: so is their organization node." :
            "Create a lexicon entry for the new key.");
        l_form->addRow(l_add_lexicon);
        // new key
        QLineEdit* l_key_edit = new QLineEdit(&l_dialog);
        l_key_edit->setMinimumWidth(350);
        l_form->addRow("Key:", l_key_edit);
        QLabel* l_key_status = new QLabel(&l_dialog);
        l_key_status->setTextFormat(Qt::PlainText);
        l_key_status->setStyleSheet("color: rgb(200, 0, 0);");
        l_form->addRow("", l_key_status);
        // existing key search
        QLineEdit* l_search = new QLineEdit(&l_dialog);
        l_search->setPlaceholderText("part of the key or of the entry label");
        l_search->setClearButtonEnabled(true);
        l_form->addRow("Search:", l_search);
        QListWidget* l_list = new QListWidget(&l_dialog);
        l_list->setMinimumHeight(200);
        l_list->setSelectionMode(QAbstractItemView::SingleSelection);
        for(const auto& l_k : l_choosable){
            QListWidgetItem* l_item = new QListWidgetItem(QString("%1  —  %2").arg(l_k.m_key).arg(l_k.m_label), l_list);
            l_item->setData(Qt::UserRole, l_k.m_key);
            l_item->setData(Qt::UserRole + 1, l_k.m_category);
            l_item->setData(Qt::UserRole + 2, QString(l_k.m_key + "\n" + l_k.m_label));
        }
        l_form->addRow("Keys:", l_list);

        QComboBox* l_type = nullptr;
        if(l_is_name){
            l_type = new QComboBox(&l_dialog);
            for(const QString& l_cat : M1MidPlane::TEIInterface::lexiconCategoryList())
                if(l_cat != "term"){
                    // same labels as the lexicon folders (see LexiconFolderInterp::inTreeDisplayText())
                    const QString l_folder = M1MidPlane::TEIInterface::lexiconFolderLabelOf(l_cat);
                    l_type->addItem(QString("%1 [%2]").arg(LexiconFolderInterp::categoryLabel(l_folder)).arg(l_folder), l_cat);
                }
            l_form->addRow("Type:", l_type);
        }
        QComboBox* l_lang = new QComboBox(&l_dialog);
        l_lang->addItem("(none)", QString());
        for(const auto& l_p : langChoices()) l_lang->addItem(QString("%1 (%2)").arg(l_p.first).arg(l_p.second), l_p.second);
        l_form->addRow("Language:", l_lang);
        QComboBox* l_rend = new QComboBox(&l_dialog);
        l_rend->addItem("(none)", QString());
        for(const auto& l_p : rendChoices()) l_rend->addItem(l_p.first, l_p.second);
        l_form->addRow("Rendering:", l_rend);

        QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
        QPushButton* l_ok = l_buttons->addButton("Create", QDialogButtonBox::AcceptRole);
        l_ok->setDefault(true);
        l_ok->setEnabled(false);
        l_form->addRow(l_buttons);

        // xml:id syntax (NCName, simplified)
        static const QRegularExpression ls_re_key(R"(^[A-Za-z_][A-Za-z0-9_.\-]*$)");
        auto l_update = [=](){
            const bool l_new = l_new_key->isChecked();
            l_form->setRowVisible(l_key_edit, l_new);
            l_form->setRowVisible(l_key_status, l_new);
            l_form->setRowVisible(l_add_lexicon, l_new);
            l_form->setRowVisible(l_search, !l_new);
            l_form->setRowVisible(l_list, !l_new);
            bool l_ok_enabled = false;
            if(l_new){
                const QString l_key = l_key_edit->text().trimmed();
                QString l_status;
                if(l_key.isEmpty()) l_status = "";
                else if(!ls_re_key.match(l_key).hasMatch())
                    l_status = "Not a valid key (letter or '_' first, then letters, digits, '_', '-', '.')";
                else if(l_existing.contains(l_key)) l_status = "This key already exists in this work";
                else l_ok_enabled = true;
                l_key_status->setText(l_status);
                if(l_type != nullptr) l_type->setEnabled(true);
            }
            else{
                QListWidgetItem* l_sel = l_list->currentItem();
                l_ok_enabled = l_sel != nullptr && !l_sel->isHidden() && l_sel->isSelected();
                // the type of an existing name is that of its entry (lexicon folder)
                if(l_type != nullptr){
                    l_type->setEnabled(false);
                    if(l_ok_enabled) l_type->setCurrentIndex(l_type->findData(l_sel->data(Qt::UserRole + 1).toString()));
                }
            }
            l_ok->setEnabled(l_ok_enabled);
        };
        auto l_filter = [=](const QString& p_text){
            const QString l_needle = p_text.trimmed();
            for(int i = 0; i < l_list->count(); i++){
                QListWidgetItem* l_item = l_list->item(i);
                l_item->setHidden(!l_needle.isEmpty() &&
                                  !l_item->data(Qt::UserRole + 2).toString().contains(l_needle, Qt::CaseInsensitive));
            }
            l_update();
        };
        connect(l_new_key, &QCheckBox::toggled, &l_dialog, [=, &l_dialog](){
            l_update();
            l_dialog.adjustSize();
            if(l_new_key->isChecked()) l_key_edit->setFocus();
            else l_search->setFocus();
        });
        connect(l_key_edit, &QLineEdit::textChanged, &l_dialog, l_update);
        connect(l_search, &QLineEdit::textChanged, &l_dialog, l_filter);
        connect(l_list, &QListWidget::itemSelectionChanged, &l_dialog, l_update);
        connect(l_list, &QListWidget::itemDoubleClicked, &l_dialog, [=, &l_dialog](){ if(l_ok->isEnabled()) l_dialog.accept(); });
        connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
        connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
        l_update();
        l_search->setFocus();
        if(l_dialog.exec() != QDialog::Accepted || !l_ok->isEnabled()) return false;

        p_out.m_new_key = l_new_key->isChecked();
        p_out.m_add_to_lexicon = !p_out.m_new_key || l_add_lexicon->isChecked();
        if(l_new_key->isChecked()){
            p_out.m_key = l_key_edit->text().trimmed();
            p_out.m_category = l_is_name ? l_type->currentData().toString() : QString("term");
        }
        else{
            QListWidgetItem* l_sel = l_list->currentItem();
            if(l_sel == nullptr) return false;
            p_out.m_key = l_sel->data(Qt::UserRole).toString();
            p_out.m_category = l_sel->data(Qt::UserRole + 1).toString();
        }
        p_out.m_lang = l_lang->currentData().toString();
        p_out.m_rend = l_rend->currentData().toString();
        return true;
    }

    /// OWNS edge from the parent of p_item (reciprocal of its BLNGS edge), nullptr if none
    static M1Store::Item_lv2* owningEdge(M1Store::Item_lv2* p_item){
        for(M1Store::Item_lv2_iterator l_it = p_item->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID) && l_it.at()->hasReciprocal()){
                M1Store::Item_lv2* l_reciprocal = l_it.at()->getReciprocalEdge_lv2();
                if(l_reciprocal->isOfType(M1Env::OWNS_SIID)) return l_reciprocal;
            }
        return nullptr;
    }

    /// "<tag> text" for chunks, label for the other nodes
    static QString debugMenuLabel(M1Store::Item_lv2* p_item){
        std::shared_ptr<Interp> l_interp = Interp::getInterp(p_item);
        QString l_text = M1Store::StorageStatic::maxLengthChop(QString(p_item->text()).replace(g_re_space, " "), 40);
        l_text.replace("&", "&&");  // no menu mnemonics
        if(TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_interp.get()))
            return QString("<%1> %2").arg(l_chunk->chunkTag()).arg(l_text);
        return l_text;
    }

    /// non-modal window showing the HTML representation (baseText()) of a node, as source and rendered
    void debugPrint(M1Env::ItemID p_id){
        M1Store::Item_lv2* l_item = M1Store::Item_lv2::getExisting(p_id);
        std::shared_ptr<Interp> l_interp = Interp::getInterp(l_item);
        QString l_html = l_interp->baseText();
        QString l_debug_html = l_interp->debugHtml(owningEdge(l_item));

        QDialog* l_dialog = new QDialog(this);
        l_dialog->setAttribute(Qt::WA_DeleteOnClose);
        l_dialog->setWindowTitle(QString("Debug Print: %1").arg(l_item->dbgShort()));
        l_dialog->resize(800, 500);
        QVBoxLayout* l_layout = new QVBoxLayout(l_dialog);

        QLabel* l_header = new QLabel(l_item->dbgShort(), l_dialog);
        l_header->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l_header->setWordWrap(true);
        l_layout->addWidget(l_header);

        QTabWidget* l_tabs = new QTabWidget(l_dialog);
        QPlainTextEdit* l_source = new QPlainTextEdit(l_html, l_tabs);
        l_source->setReadOnly(true);
        l_source->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        l_tabs->addTab(l_source, "HTML source");
        QTextBrowser* l_rendered = new QTextBrowser(l_tabs);
        l_rendered->setHtml(l_html);
        l_tabs->addTab(l_rendered, "Rendered");
        QTextBrowser* l_debug = new QTextBrowser(l_tabs);
        l_debug->setHtml(l_debug_html);
        l_tabs->addTab(l_debug, "Debug info");
        l_layout->addWidget(l_tabs);

        QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Close, l_dialog);
        connect(l_buttons, &QDialogButtonBox::rejected, l_dialog, &QDialog::close);
        l_layout->addWidget(l_buttons);
        l_dialog->show();
    }

    /// format of the character at p_pos (empty format if none)
    QTextCharFormat charAt(int p_pos) const{
        QTextBlock l_block = document()->findBlock(p_pos);
        for(QTextBlock::iterator l_it = l_block.begin(); !l_it.atEnd(); ++l_it){
            QTextFragment l_frag = l_it.fragment();
            if(l_frag.isValid() && p_pos >= l_frag.position() && p_pos < l_frag.position() + l_frag.length())
                return l_frag.charFormat();
        }
        return QTextCharFormat();
    }

    /**
     * @brief format to give to text typed at p_pos: that of the chunk text before it, otherwise of the chunk
     * text after it, otherwise of an adjacent separator. False if none (e.g. between two synthetic objects)
     */
    bool formatForInsertion(int p_pos, QTextCharFormat& p_fmt) const{
        QTextBlock l_block = document()->findBlock(p_pos);
        QTextCharFormat l_before = p_pos > l_block.position() ? charAt(p_pos - 1) : QTextCharFormat();
        QTextCharFormat l_after = p_pos < l_block.position() + l_block.length() - 1 ? charAt(p_pos) : QTextCharFormat();
        int l_kb = l_before.intProperty(TEIEdit::PropKind);
        int l_ka = l_after.intProperty(TEIEdit::PropKind);
        if(l_kb == TEIEdit::KindText) p_fmt = l_before;
        else if(l_ka == TEIEdit::KindText) p_fmt = l_after;
        else if(l_kb == TEIEdit::KindSeparator) p_fmt = l_before;
        else if(l_ka == TEIEdit::KindSeparator) p_fmt = l_after;
        else return false;
        return true;
    }

    /// inserts text typed or pasted, replacing the selection if any, within the phase 1 constraints
    void insertChecked(QString p_text){
        static const QRegularExpression l_re_breaks(R"([\r\n\x{2028}\x{2029}\t]+)");
        p_text.replace(l_re_breaks, " ");
        if(p_text.isEmpty()) return;

        QTextCursor l_cur = textCursor();
        QTextCharFormat l_fmt;
        if(l_cur.hasSelection()){
            RangeInfo l_info = analyzeRange(l_cur.selectionStart(), l_cur.selectionEnd(), true);
            if(!l_info.m_ok) return;
            if(l_info.m_single_chunk) l_fmt = l_info.m_chunk_fmt;
            else if(!formatForInsertion(l_cur.selectionStart(), l_fmt)) return;
        }
        else if(!formatForInsertion(l_cur.position(), l_fmt)) return;

        l_cur.beginEditBlock();
        l_cur.removeSelectedText();
        l_cur.insertText(p_text, l_fmt);
        l_cur.endEditBlock();
        setTextCursor(l_cur);
    }

    /// ItemID of the note whose marker is under p_pos (viewport coordinates), G_VOID_ITEM_ID otherwise
    M1Env::ItemID noteAt(const QPointF& p_pos) const{
        QPointF l_doc_pos = p_pos + QPointF(horizontalScrollBar()->value(), verticalScrollBar()->value());
        int l_p = document()->documentLayout()->hitTest(l_doc_pos, Qt::ExactHit);
        if(l_p < 0) return M1Store::G_VOID_ITEM_ID;
        // the hit position is the nearest character boundary --> the marker is either just after or just before
        for(int l_q : {l_p, l_p - 1}){
            if(l_q < 0) continue;
            QTextCharFormat l_fmt = charAt(l_q);
            if(l_fmt.objectType() == TEIEdit::NoteObjectType) return l_fmt.property(TEIEdit::PropItemId).toULongLong();
        }
        return M1Store::G_VOID_ITEM_ID;
    }

    void openNoteEditor(M1Env::ItemID p_note);

    /**
     * @brief joined text of a container chunk (label "[tag] text" of <name>, <term>, <q>, ... and of their lexicon entries)
     *
     * The children are joined exactly as they are displayed: each one preceded by its PCTLF (leading separator, except for
     * the first one) and followed by its PCTRT (trailing punctuation), so that a word split between chunks ("marke" + "t")
     * is joined without a space. Notes and block-level chunks contribute nothing but their PCTRT
     */
    static QString joinedText(TEI_Container* p_container){
        QString l_ret;
        for(const auto& l_child : p_container->descendants()){
            TEI_ChunkInterp* l_chunk = dynamic_cast<TEI_ChunkInterp*>(l_child.get());
            if(l_chunk == nullptr) continue;
            const QString& l_tag = l_chunk->chunkTag();
            const bool l_skipped = l_tag == "note" || l_chunk->isBlockLevel();
            if(!l_skipped){
                const QString l_text = l_chunk->descendants().empty() ? QString(l_chunk->myself()->text()) : joinedText(l_chunk);
                if(!l_ret.isEmpty()) l_ret += l_chunk->myself()->getField(M1Env::PCTLF_SIID);
                l_ret += l_text;
            }
            l_ret += l_chunk->myself()->getField(M1Env::PCTRT_SIID);
        }
        return l_ret.simplified();
    }

    /// document position of the first character of the chunk text containing p_pos
    int chunkTextStart(int p_pos) const{
        QTextCharFormat l_fmt = charAt(p_pos);
        const QVariant l_id = l_fmt.property(TEIEdit::PropItemId);
        const int l_block_start = document()->findBlock(p_pos).position();
        while(p_pos > l_block_start){
            QTextCharFormat l_prev = charAt(p_pos - 1);
            if(l_prev.intProperty(TEIEdit::PropKind) != TEIEdit::KindText || l_prev.property(TEIEdit::PropItemId) != l_id) break;
            p_pos--;
        }
        return p_pos;
    }

    /// p_item, its parent, grand-parent, ... (through the OWNS edges)
    static QList<M1Store::Item_lv2*> ancestorPath(M1Store::Item_lv2* p_item){
        QList<M1Store::Item_lv2*> l_ret;
        while(p_item != nullptr && !l_ret.contains(p_item)){
            l_ret.append(p_item);
            M1Store::Item_lv2* l_edge = owningEdge(p_item);
            p_item = l_edge == nullptr ? nullptr : l_edge->getOrigin_lv2();
        }
        return l_ret;
    }

    /// first / last leaf chunk below p_item (p_item itself if it has no TEI descendants)
    static M1Store::Item_lv2* firstLeaf(M1Store::Item_lv2* p_item){ return edgeLeaf(p_item, true); }
    static M1Store::Item_lv2* lastLeaf(M1Store::Item_lv2* p_item){ return edgeLeaf(p_item, false); }
    static M1Store::Item_lv2* edgeLeaf(M1Store::Item_lv2* p_item, bool p_first){
        for(int l_guard = 0; l_guard < 100; l_guard++){
            TEI_Container* l_c = dynamic_cast<TEI_Container*>(Interp::getInterp(p_item).get());
            if(l_c == nullptr) return p_item;
            M1Store::Item_lv2* l_next = nullptr;
            const auto& l_desc = l_c->descendants();
            if(p_first){
                for(auto l_it = l_desc.begin(); l_it != l_desc.end() && l_next == nullptr; ++l_it)
                    if(dynamic_cast<TEI_Container*>(l_it->get()) != nullptr) l_next = (*l_it)->myself();
            }
            else{
                for(auto l_it = l_desc.rbegin(); l_it != l_desc.rend() && l_next == nullptr; ++l_it)
                    if(dynamic_cast<TEI_Container*>(l_it->get()) != nullptr) l_next = (*l_it)->myself();
            }
            if(l_next == nullptr) return p_item;
            p_item = l_next;
        }
        return p_item;
    }

    /// "<tag>" of a chunk, label otherwise
    static QString tagOf(M1Store::Item_lv2* p_item){
        QString l_tag = p_item->getField(M1Env::TEI_TAG_NAME_SIID);
        return l_tag.length() > 0 ? QString("<%1>").arg(l_tag) : QString(p_item->text());
    }

    /// new (unlinked) TEXT_CHUNK vertex
    static M1Store::Item_lv2* newChunk(const QString& p_label, const QString& p_tag){
        M1Store::Item_lv2* l_chunk = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_label);
        l_chunk->setType(M1Env::TEXT_CHUNK_SIID);
        l_chunk->setFieldEdge(p_tag, M1Env::TEI_TAG_NAME_SIID);
        TEIInterface::setNewGuid(l_chunk);     // <q>, <head>
        return l_chunk;
    }

    /// field edges are only unlinked, never deleted (they are recycled by the GC)
    static void setOrClearField(M1Store::Item_lv2* p_item, const M1Env::SpecialItemID p_field_type, const QString& p_value){
        M1Store::Item_lv2* l_field_edge = p_item->getFieldEdge(p_field_type);
        if(p_value.length() == 0){
            if(l_field_edge != nullptr) l_field_edge->unlinkEdge();
        }
        else if(l_field_edge == nullptr || l_field_edge->text() != p_value)
            p_item->setFieldEdge(p_value, p_field_type);
    }

    /// underline color of a chunk type
    static QColor chunkBoxColor(const QString& p_tag){
        static const QMap<QString, QColor> l_colors{
            {"title",      QColor(0, 150, 0)},
            {"q",          QColor(230, 120, 0)},
            {"hi",         QColor(0, 90, 220)},
            {"foreign",    QColor(210, 160, 0)},
            {"span",       QColor(150, 150, 150)},
            {"formula",    QColor(0, 190, 220)},
            {"code",       QColor(60, 60, 60)},
            {"ref",        QColor(0, 160, 160)},
            {"bibl",       QColor(140, 80, 20)},
            {"author",     QColor(200, 0, 200)},
            {"date",       QColor(220, 0, 0)},
            {"publisher",  QColor(120, 0, 200)},
            {"pubPlace",   QColor(120, 120, 0)},
            {"citedRange", QColor(0, 120, 80)},
            {"biblScope",  QColor(0, 60, 140)}};
        return l_colors.value(p_tag, QColor(255, 0, 120));
    }

    /**
     * @brief Display options, done with extra selections (not char formats) --> the document, its undo
     * history and its modified state are untouched:
     * - "Terms/Names" unticked: the background of the <name> / <term> runs (the only chunks with a background in
     *   their char format) is overlaid with the editor background (white)
     * - "Chunks": each run of text belonging to a boxable inline chunk is underlined in the color
     *   of its innermost chunk. Nested chunks only show the innermost one
     */
    void updateExtraSelections(){
        QList<QTextEdit::ExtraSelection> l_selections;
        if(!m_show_names_terms)
            for(QTextBlock l_block = document()->begin(); l_block.isValid(); l_block = l_block.next())
                for(QTextBlock::iterator l_it = l_block.begin(); !l_it.atEnd(); ++l_it){
                    QTextFragment l_frag = l_it.fragment();
                    if(!l_frag.isValid() || !l_frag.charFormat().hasProperty(QTextFormat::BackgroundBrush)) continue;
                    QTextEdit::ExtraSelection l_sel;
                    l_sel.cursor = QTextCursor(document());
                    l_sel.cursor.setPosition(l_frag.position());
                    l_sel.cursor.setPosition(l_frag.position() + l_frag.length(), QTextCursor::KeepAnchor);
                    l_sel.format.setBackground(Qt::white);
                    l_selections.append(l_sel);
                }
        if(m_show_chunks){
            QString l_key; int l_rs = 0, l_re = 0;
            auto l_flush = [&](){
                if(l_key.isEmpty() || l_re <= l_rs) return;
                QTextEdit::ExtraSelection l_sel;
                l_sel.cursor = QTextCursor(document());
                l_sel.cursor.setPosition(l_rs);
                l_sel.cursor.setPosition(l_re, QTextCursor::KeepAnchor);
                l_sel.format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
                l_sel.format.setUnderlineColor(chunkBoxColor(l_key.section(':', 1)));
                l_selections.append(l_sel);
            };
            for(QTextBlock l_block = document()->begin(); l_block.isValid(); l_block = l_block.next())
                for(QTextBlock::iterator l_it = l_block.begin(); !l_it.atEnd(); ++l_it){
                    QTextFragment l_frag = l_it.fragment();
                    if(!l_frag.isValid()) continue;
                    QString l_chain = l_frag.charFormat().stringProperty(TEIEdit::PropBoxChain);
                    QString l_k = l_chain.isEmpty() ? QString() : l_chain.section(';', -1);
                    int l_s = l_frag.position(), l_e = l_s + l_frag.length();
                    if(!l_k.isEmpty() && l_k == l_key && l_s == l_re) l_re = l_e;
                    else{
                        l_flush();
                        l_key = l_k; l_rs = l_s; l_re = l_e;
                    }
                }
            l_flush();
        }
        setExtraSelections(l_selections);
    }

    M1Store::Item_lv2* m_root_item;
    bool m_show_chunks = false;         ///< "Chunks" option (chunk underlines)
    bool m_show_names_terms = true;     ///< "Terms/Names" option (<name> / <term> backgrounds)
    qreal m_ui_font_size = 0;           ///< default font size from the UI style (used when the setting is 0)
    std::shared_ptr<Interp> m_root;     ///< keeps the root Interp alive while the editor exists
    TEI_NoteMarkerHandler* m_note_handler;

    QMap<M1Env::ItemID, TEI_DocBuilder::TextRecord> m_text_records;
    QMap<TEI_DocBuilder::SepKey, QString> m_sep_records;
    int m_synthetic_len = 0;
    int m_block_count = 0;
    bool m_refresh_pending = false;
};

/** --------------------------------------------------------------- TEI_NoteDialog ---------------------------------
 * @brief pop-up editor for the content of a <note> (itself a TEI_TextEdit rooted at the note chunk,
 * so notes within notes work the same way)
 */
class TEI_NoteDialog : public QDialog{
    Q_OBJECT
public:
    TEI_NoteDialog(M1Store::Item_lv2* p_note, QWidget* p_parent) : QDialog(p_parent){
        QString l_n = p_note->getField(M1Env::TEI_N_ATTR_SIID);
        setWindowTitle(QString("Note %1").arg(l_n));
        resize(600, 300);

        QVBoxLayout* l_layout = new QVBoxLayout(this);
        m_edit = new TEI_TextEdit(p_note, this);
        l_layout->addWidget(m_edit);

        QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        l_layout->addWidget(l_buttons);
        connect(l_buttons, &QDialogButtonBox::accepted, this, [this](){ if(m_edit->saveToGraph()) accept(); });
        connect(l_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
    TEI_TextEdit* editor(){return m_edit;}

    void reject() override{
        if(m_edit->document()->isModified() &&
           QMessageBox::question(this, "Note", "Discard the changes made to this note?") != QMessageBox::Yes)
            return;
        QDialog::reject();
    }
private:
    TEI_TextEdit* m_edit;
};

void TEI_TextEdit::openNoteEditor(M1Env::ItemID p_note){
    M1Store::Item_lv2* l_note = M1Store::Item_lv2::getExisting(p_note);
    TEI_NoteDialog l_dialog(l_note, this);
    connect(l_dialog.editor(), &TEI_TextEdit::graphUpdated, this, &TEI_TextEdit::noteSaved);
    // "Chunks" / "Terms/Names" options inherited from the calling editor (state at the time the pop-up opens)
    l_dialog.editor()->setShowChunks(m_show_chunks);
    l_dialog.editor()->setShowNamesTerms(m_show_names_terms);
    l_dialog.exec();
}

} // namespace M1MidPlane

/** --------------------------------------------------------------- TEI_Container ---------------------------------
 * @brief M1MidPlane::TEI_Container::get_edit_widget: Save / Revert bar + TEI_TextEdit
 */
QWidget* M1MidPlane::TEI_Container::get_edit_widget(){
    qCDebug(g_cat_interp_base).noquote() << "TEI_Container::get_edit_widget()" << m_myself->dbgShort();

    QWidget* l_panel = new QWidget();
    QVBoxLayout* l_layout = new QVBoxLayout(l_panel);

    QWidget* l_bar = new QWidget(l_panel);
    QHBoxLayout* l_bar_layout = new QHBoxLayout(l_bar);
    l_bar_layout->setContentsMargins(0, 0, 0, 0);
    QToolButton* l_save = new QToolButton(l_bar);
    l_save->setIcon(QIcon(M1Env::SAVE_ICON_PATH));
    l_save->setToolTip("Save");
    QToolButton* l_revert = new QToolButton(l_bar);
    l_revert->setIcon(QIcon(M1Env::UNDO_ICON_PATH));
    l_revert->setToolTip("Revert");
    QLabel* l_status = new QLabel(l_bar);
    // display font size (editor setting stored in the LMDB util table, not part of the TEI text)
    QSpinBox* l_font_size = new QSpinBox(l_bar);
    l_font_size->setRange(0, 48);
    l_font_size->setSpecialValueText("Default");
    l_font_size->setSuffix(" pt");
    l_font_size->setToolTip("Editor font size (display only)");
    l_font_size->setValue(M1Store::StorageStatic::teiEditorFontSize());
    // structural edit: selection --> inline <q>
    QToolButton* l_new_quote = new QToolButton(l_bar);
    l_new_quote->setIcon(QIcon(M1Env::HL_QUOTE_ICON_PATH));
    l_new_quote->setToolTip("New <quote>");
    QToolButton* l_new_hi = new QToolButton(l_bar);
    l_new_hi->setIcon(QIcon(M1Env::HIGHLIGHTER_ICON_PATH));
    l_new_hi->setToolTip("New <hi>");
    // structural edit: selection --> inline <name> / <term> with its key (lexicon entry of the work)
    QToolButton* l_new_name = new QToolButton(l_bar);
    l_new_name->setIcon(QIcon(M1Env::ADD_NAME_ICON_PATH));
    l_new_name->setToolTip("Add name");
    QToolButton* l_new_term = new QToolButton(l_bar);
    l_new_term->setIcon(QIcon(M1Env::ADD_TERM_ICON_PATH));
    l_new_term->setToolTip("Add term");
    l_bar_layout->addWidget(l_save);
    l_bar_layout->addWidget(l_revert);
    l_bar_layout->addWidget(l_new_quote);
    l_bar_layout->addWidget(l_new_hi);
    l_bar_layout->addWidget(l_new_name);
    l_bar_layout->addWidget(l_new_term);
    l_bar_layout->addWidget(l_status);
    l_bar_layout->addStretch(1);
    QCheckBox* l_chunks = new QCheckBox("Chunks", l_bar);
    l_chunks->setToolTip("Underline the inline chunks in colors according to their type (display only)");
    l_bar_layout->addWidget(l_chunks);
    QCheckBox* l_names_terms = new QCheckBox("Terms/Names", l_bar);
    l_names_terms->setChecked(true);
    l_names_terms->setToolTip("Pink / purple background of the <name> / <term> chunks (display only)");
    l_bar_layout->addWidget(l_names_terms);
    l_bar_layout->addWidget(new QLabel("Font size:", l_bar));
    l_bar_layout->addWidget(l_font_size);
    l_layout->addWidget(l_bar);

    TEI_TextEdit* l_edit = new TEI_TextEdit(m_myself, l_panel);
    l_layout->addWidget(l_edit);

    QObject::connect(l_save, &QToolButton::clicked, l_edit, &TEI_TextEdit::saveToGraph);
    QObject::connect(l_chunks, &QCheckBox::toggled, l_edit, &TEI_TextEdit::setShowChunks);
    QObject::connect(l_names_terms, &QCheckBox::toggled, l_edit, &TEI_TextEdit::setShowNamesTerms);
    QObject::connect(l_new_quote, &QToolButton::clicked, l_edit, &TEI_TextEdit::newQuote);
    QObject::connect(l_new_hi, &QToolButton::clicked, l_edit, &TEI_TextEdit::newHi);
    QObject::connect(l_new_name, &QToolButton::clicked, l_edit, &TEI_TextEdit::newName);
    QObject::connect(l_new_term, &QToolButton::clicked, l_edit, &TEI_TextEdit::newTerm);
    // nodes added / moved: tree rows must be re-created (the Interps of the changed containers were reset by the editor)
    QObject::connect(l_edit, &TEI_TextEdit::structureChanged, this, [this, l_panel, l_edit](){
        // both trees are rebuilt through the main window (this Interp's row may belong to either of them), without
        // performPostUpdate(), whose emitSignals() would replace this editor and switch to the HTML tab.
        // Deferred to the next event loop pass (not inside the button click / just after the modal pop-up)
        if(m_tree_row == nullptr || m_tree_row->treeDisplay() == nullptr) return;
        M1UI::MainWindow* l_main_window = m_tree_row->treeDisplay()->mainWindow();
        QPointer<TEI_TextEdit> l_edit_ptr = l_edit;
        QTimer::singleShot(0, l_panel, [l_main_window, l_edit_ptr](){
            l_main_window->refreshTrees();
            // the rebuilt trees give the focus to their root row --> back to the editor
            if(l_edit_ptr != nullptr) l_edit_ptr->setFocus(Qt::OtherFocusReason);
        });
    });
    QObject::connect(l_font_size, &QSpinBox::valueChanged, l_edit, [l_edit](int p_size){
        l_edit->applyFontSize(p_size);
        M1Store::StorageStatic::setTeiEditorFontSize(p_size);
    });
    QObject::connect(l_revert, &QToolButton::clicked, l_edit, [l_edit](){
        if(!l_edit->document()->isModified() ||
           QMessageBox::question(l_edit, "Revert", "Discard all unsaved changes?") == QMessageBox::Yes)
            l_edit->rebuild();
    });
    QObject::connect(l_edit->document(), &QTextDocument::modificationChanged, l_status, [l_status](bool p_modified){
        l_status->setText(p_modified ? "<i>modified</i>" : "");
    });
    QObject::connect(l_edit, &TEI_TextEdit::graphUpdated, this, [this](){
        // not performPostUpdate(): its emitSignals() would replace this editor (closing the current Edit tab --> Qt jumps
        // to a neighbouring tab) and switch to the HTML tab
        if(m_tree_row != nullptr) m_tree_row->performPostEditorSave();
    });

    return l_panel;
}

/**
 * @brief default: a block-level node holding its heading and descendants (<p>, <cell>, root <note>, ...)
 */
void M1MidPlane::TEI_Container::buildTextDoc(TEI_DocBuilder& p_builder){
    QTextBlockFormat l_bf;
    l_bf.setBottomMargin(6);
    p_builder.beginBlockOwner(m_myself, l_bf);
    p_builder.buildContent(this);
    p_builder.endBlockOwner();
}

/** --------------------------------------------------------------- TEI_DivInterp ---------------------------------
 * @brief nested divs are frames, the root div uses the document's root frame
 */
void M1MidPlane::TEI_DivInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    bool l_root = p_builder.isRoot(this);
    if(!l_root) p_builder.beginFrame(m_myself);
    p_builder.beginBlockOwner(m_myself, QTextBlockFormat());
    p_builder.buildChildren(this);
    p_builder.endBlockOwner();
    if(!l_root) p_builder.endFrame();
}

/** --------------------------------------------------------------- TEI_ChunkInterp ---------------------------------
 * @brief block-level chunks (head, lg, l, cit, title page lines) get their own block(s), the others are inline runs of text
 */
bool M1MidPlane::TEI_ChunkInterp::isBlockLevel() const{
    return m_chunk_tag == "head" || m_chunk_tag == "lg" || m_chunk_tag == "l" || m_chunk_tag == "cit" ||
           TEIInterface::titlePageTags().contains(m_chunk_tag);
}

void M1MidPlane::TEI_ChunkInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    // <note>: atomic "[n]" marker in the text, its content is edited in a pop-up (unless it is the root)
    if(m_chunk_tag == "note"){
        if(p_builder.isRoot(this)) TEI_Container::buildTextDoc(p_builder);
        else p_builder.insertNoteMarker(m_myself, m_myself->getField(M1Env::TEI_N_ATTR_SIID));
        return;
    }

    bool l_relabel = TEIEdit::g_relabel_tags.contains(m_chunk_tag) && !descendants().empty();
    if(l_relabel) p_builder.pushAncestor(m_myself->item_id());

    if(isBlockLevel()){
        QTextBlockFormat l_bf;
        QTextCharFormat l_cf;
        if(m_chunk_tag == "head"){
            l_cf.setFontWeight(QFont::Bold);
            l_bf.setTopMargin(6);
            l_bf.setBottomMargin(6);
        }
        else if(m_chunk_tag == "lg"){
            l_bf.setLeftMargin(30);
            l_cf.setFontItalic(true);
        }
        else if(m_chunk_tag == "l") l_bf.setBottomMargin(0);
        // title page lines: centered, <titlePart> main / sub in bold, other <titlePart>s in small capitals
        else if(TEIInterface::titlePageTags().contains(m_chunk_tag)){
            l_bf.setAlignment(Qt::AlignHCenter);
            l_bf.setTopMargin(3);
            l_bf.setBottomMargin(3);
            if(m_chunk_tag == "titlePart"){
                const QString l_type = m_myself->getField(M1Env::TEI_TYPE_ATTR_SIID);
                if(l_type.isEmpty() || l_type == "main" || l_type == "sub") l_cf.setFontWeight(QFont::Bold);
                else l_cf.setFontCapitalization(QFont::SmallCaps);
            }
        }
        // <cit>: indented like its <quote>, so that the <bibl> (in a continuation block of the <cit>,
        // top margin 0) sits right under the quote, which has no bottom margin there (PropInCit)
        else if(m_chunk_tag == "cit"){
            l_bf.setLeftMargin(30);
            l_bf.setBottomMargin(6);
            l_bf.setProperty(TEIEdit::PropInCit, true);
        }
        p_builder.beginBlockOwner(m_myself, l_bf, l_cf);
        p_builder.buildContent(this);
        p_builder.endBlockOwner();
    }
    else{
        QTextCharFormat l_cf;
        QString l_rend = m_myself->getField(M1Env::TEI_REND_ATTR_SIID);
        if(m_chunk_tag == "name") l_cf.setBackground(QColor("#fdd"));
        else if(m_chunk_tag == "term") l_cf.setBackground(QColor("#ddf"));
        else if(m_chunk_tag == "title") l_cf.setFontItalic(true);
        else if(m_chunk_tag == "q"){
            if(l_rend == "italic") l_cf.setFontItalic(true);
            else if(l_rend == "bold") l_cf.setFontWeight(QFont::Bold);
            else if(l_rend == "underline") l_cf.setFontUnderline(true);
        }
        // <foreign>, <span>, <formula>, <code> without @rend: their own default rendering
        else if(l_rend.isEmpty() && m_chunk_tag == "foreign") l_cf.setFontItalic(true);
        else if(l_rend.isEmpty() && m_chunk_tag == "span") {}
        else if(l_rend.isEmpty() && m_chunk_tag == "formula"){
            l_cf.setFontItalic(true);
            l_cf.setFontFamilies(QStringList{"serif"});
        }
        else if(l_rend.isEmpty() && m_chunk_tag == "code"){
            l_cf.setFontFamilies(QStringList{"monospace"});
            l_cf.setFontFixedPitch(true);
        }
        // <hi> (and the above with a @rend): italic unless @rend says otherwise
        else if(m_chunk_tag == "hi" || m_chunk_tag == "foreign" || m_chunk_tag == "span" || m_chunk_tag == "formula" || m_chunk_tag == "code"){
            if(l_rend == "normal") {}
            else if(l_rend == "bold") l_cf.setFontWeight(QFont::Bold);
            else if(l_rend == "underline") l_cf.setFontUnderline(true);
            else if(l_rend == "sup") l_cf.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
            else if(l_rend == "sub") l_cf.setVerticalAlignment(QTextCharFormat::AlignSubScript);
            else l_cf.setFontItalic(true);
        }
        else if(m_chunk_tag == "ref"){
            QString l_target = m_myself->getField(M1Env::TEI_TARGET_ATTR_SIID);
            if(l_target.length() > 0){
                l_cf.setAnchor(true);
                l_cf.setAnchorHref(l_target);
                l_cf.setForeground(QColor(0, 0, 200));
                l_cf.setFontUnderline(true);
            }
        }
        // chunk underlines ("Chunks" display option): <name> and <term> keep their background colors instead,
        // plain text runs (Characters) are not boxed
        if(m_chunk_tag != "name" && m_chunk_tag != "term" && m_chunk_tag != "Characters"){
            QString l_chain = p_builder.boxChain();
            if(!l_chain.isEmpty()) l_chain += ";";
            l_chain += QString("%1:%2").arg(m_myself->item_id()).arg(m_chunk_tag);
            l_cf.setProperty(TEIEdit::PropBoxChain, l_chain);
        }
        p_builder.pushStyle(l_cf);
        // <q>: the quotation marks are not in the source text
        if(m_chunk_tag == "q") p_builder.insertSynthetic("“");
        p_builder.buildContent(this);
        if(m_chunk_tag == "q") p_builder.insertSynthetic("”");
        p_builder.popStyle();
    }

    if(l_relabel) p_builder.popAncestor();
}

/** --------------------------------------------------------------- TEI_TableInterp, TEI_RowInterp ---------------------------------
 * @brief QTextTable. A row opened on its own is shown as a one-row table
 */
void M1MidPlane::TEI_TableInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    p_builder.beginBlockOwner(m_myself, QTextBlockFormat());
    // caption
    std::shared_ptr<Interp> l_heading = headingInterp();
    if(TEI_Container* l_hc = dynamic_cast<TEI_Container*>(l_heading.get())) p_builder.buildNode(l_hc);

    QList<TEI_Container*> l_rows;
    for(const auto& l_d : descendants())
        if(TEI_RowInterp* l_row = dynamic_cast<TEI_RowInterp*>(l_d.get())) l_rows.append(l_row);
    p_builder.buildTable(m_myself, l_rows);
    p_builder.endBlockOwner();
}

void M1MidPlane::TEI_RowInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    // only reached as root: as part of a table, rows are handled by TEI_DocBuilder::buildTable()
    p_builder.buildTable(nullptr, QList<TEI_Container*>{this});
}

/** --------------------------------------------------------------- TEI_FigureInterp ---------------------------------
 * @brief centered image followed by its caption
 */
void M1MidPlane::TEI_FigureInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    QTextBlockFormat l_bf;
    l_bf.setAlignment(Qt::AlignHCenter);
    l_bf.setBottomMargin(6);
    p_builder.beginBlockOwner(m_myself, l_bf);
    p_builder.insertImage(QUrl::fromPercentEncoding(m_myself->getField(M1Env::TEI_GRAPHIC_SIID).toUtf8()));
    p_builder.buildChildren(this);
    p_builder.endBlockOwner();
}

/** --------------------------------------------------------------- TEI_QuoteInterp ---------------------------------
 * @brief indented italic block(s)
 */
void M1MidPlane::TEI_QuoteInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    QTextBlockFormat l_bf;
    l_bf.setLeftMargin(30);
    l_bf.setBottomMargin(p_builder.ownerFormat().boolProperty(TEIEdit::PropInCit) ? 0 : 6);
    QTextCharFormat l_cf;
    l_cf.setFontItalic(true);
    p_builder.beginBlockOwner(m_myself, l_bf, l_cf);
    p_builder.buildContent(this);
    p_builder.endBlockOwner();
}

/** --------------------------------------------------------------- TEI_EgInterp ---------------------------------
 * @brief indented block like a paragraph-level <quote>, upright, in a fixed-width font (as an inline <code>), line breaks
 * kept as soft breaks
 */
void M1MidPlane::TEI_EgInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    QTextBlockFormat l_bf;
    l_bf.setLeftMargin(30);
    l_bf.setBottomMargin(6);
    QTextCharFormat l_cf;
    l_cf.setFontFamilies(QStringList{"monospace"});
    l_cf.setFontFixedPitch(true);
    p_builder.beginBlockOwner(m_myself, l_bf, l_cf);
    p_builder.beginPreserveLines();
    p_builder.buildContent(this);
    p_builder.endPreserveLines();
    p_builder.endBlockOwner();
}

/** --------------------------------------------------------------- TEI_ListInterp, TEI_ItemInterp ---------------------------------
 * @brief QTextList, one bullet per <item> (further blocks of an item are indented, without bullet)
 */
void M1MidPlane::TEI_ListInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    QString l_type = m_myself->getField(M1Env::TEI_LIST_TYPE_SIID);
    p_builder.beginBlockOwner(m_myself, QTextBlockFormat());
    p_builder.beginList(m_myself, (l_type == "ordered" || l_type == "numbered") ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
    p_builder.buildChildren(this);
    p_builder.endList();
    p_builder.endBlockOwner();
}

void M1MidPlane::TEI_ItemInterp::buildTextDoc(TEI_DocBuilder& p_builder){
    p_builder.beginBlockOwner(m_myself, QTextBlockFormat());
    p_builder.markListItem();
    p_builder.buildContent(this);
    p_builder.endBlockOwner();
}

#include "m1C_interp_tei_edit.moc"
