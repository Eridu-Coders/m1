#ifndef INTERP_H
#define INTERP_H

#include "m1B_lv2_item.h"

#include <QWidget>
#include <QGraphicsScene>
#include <QDrag>
#include <QEvent>
#include <QVBoxLayout>
#include <QTimer>
#include <QTextEdit>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QPointer>
#include <QFormLayout>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QHash>
#include <QSet>

#include <memory>
#include <functional>

class QMenu;

namespace M1MidPlane{
    class Interp;
    class TEI_DocBuilder;
}

namespace M1UI{

class TreeDisplay;

/*
class InterpStaticConstructor{
public:
    InterpStaticConstructor();
};
*/
/**
 * @brief Event filter swallowing the focus events (in and out) of the widgets it is installed on
 *
 * Installed on the tree rows (see TreeRow::blockFocusEvents()) so that they do not react to focus changes. All other events are
 * passed on unchanged.
 *
 * @par Associated type (gen_graph_init.py)
 * none (user interface helper, not an Interp)
 *
 * @par TEI XML tag
 * none
 */
class FocusEventsBlocker : public QObject
{
    Q_OBJECT
public:
    explicit FocusEventsBlocker(QObject *p_parent = nullptr) : QObject(p_parent) {}

protected:
    bool eventFilter(QObject *p_watched, QEvent *p_event) override
    {
        if (p_watched->isWidgetType() && (p_event->type() == QEvent::FocusIn || p_event->type() == QEvent::FocusOut)) {
            qCDebug(g_cat_interp_drag) << "focus event: " << p_event << " intercepted";
            return true;
        }
        return QObject::eventFilter(p_watched, p_event); // Pass unhandled events to the base class
    }
};

/**
 * @brief One row of a tree display (TreeDisplay): an edge of the graph and the item it leads to
 *
 * Holds the edge and the Interp of its target (of the edge itself for simple edges, i.e. fields), which supplies the text,
 * icons, HTML and edit widget. The row itself deals with the painting (open/close mark, icons, text), the mouse (selection,
 * double click, long press), Drag & Drop, the context menu, and sends the HTML, edit widget and focused vertex to the
 * right-hand panels (see emitSignals()).
 *
 * @par Associated type (gen_graph_init.py)
 * none of its own: any edge, whatever its type
 *
 * @par TEI XML tag
 * none
 */
class TreeRow : public QWidget{
    Q_OBJECT
    // friend class InterpStaticConstructor;
private:
    // icon of the open rows (descendants displayed)
    static QIcon cm_open;
    // icon of the closed rows (descendants hidden)
    static QIcon cm_closed;
    // static QList<M1Store::Item_lv2*> cm_gratt;
    // all the rows created since the last clear_row_list() (used to invalidate their caches)
    static std::vector<TreeRow*> cm_row_list;
    // how long the mouse button must be held to start a drag (ms)
    const int HOLD_DELAY = 800;

    // depth of the row in the tree
    int m_depth;
    // height of the row, also used as the horizontal unit (pixels, from the font height)
    int m_target_height;
    // vertical position of the text baseline (pixels)
    int m_target_baseline;
    // margin around the icons (pixels)
    int m_target_padding;
    // width and height of the icons (pixels)
    int m_icon_size;
    // horizontal position of the open/close icon (pixels, depends on the depth)
    int m_oc_x;

    // the tree display this row belongs to
    M1UI::TreeDisplay* m_td_parent = nullptr;;

    // drag marker at the top of the row (with m_drag_bottom: the whole row is marked)
    bool m_drag_top = false;
    // drag marker at the bottom of the row (with m_drag_top: the whole row is marked)
    bool m_drag_bottom = false;
    // currently unused (only copied by copyFrom())
    bool m_block_emit = false;

    // to avoid issuing spurious debug messages upon delete after debug system has been closed
    bool m_freeze_debug = false;

    // measures how long the mouse button is held (see HOLD_DELAY)
    QTimer m_hold_timer;

    // the edge this row represents
    M1Store::Item_lv2* m_edge;
    // Interp of the edge's target (of the edge itself if it is a simple edge)
    std::shared_ptr<M1MidPlane::Interp> m_target;

    // HTML of the row, "" if it must be generated again
    QString m_html_cache;

    // paints the open or closed icon, according to the state of the edge
    void paintOpenClose(QPainter& p);
    // starts the drag of this row (data: ItemIDs of the target and of the edge)
    void initiateDrag();
    // empties the HTML cache of this row
    void invalidateCache();
    // static InterpStaticConstructor cm_the_init;
public:
    // loads the open and closed icons
    static void init();
    // declared but never defined nor used
    static TreeRow* getTreeRow(M1Store::Item_lv2* p_edge, M1UI::TreeDisplay* p_parent, int p_depth);
    // empties the HTML caches of all the rows
    static void invalidateAllCaches();
    // empties the list of rows (does not delete the rows)
    static void clear_row_list(){cm_row_list.clear();}

    // creates the row of an edge and adds it to the tree
    TreeRow(M1Store::Item_lv2* p_edge, M1UI::TreeDisplay* p_tree, int p_depth);
    // destructor (only writes a debug message, unless freezeDebug() was called)
    virtual ~TreeRow();
    // no more debug message from the destructor (used when the application closes)
    void freezeDebug(){m_freeze_debug = true;}
    // the tree display this row belongs to
    M1UI::TreeDisplay* treeDisplay() const {return m_td_parent;}
    // creates an empty row (no edge, no target)
    TreeRow();
    // copy constructor (see copyFrom())
    TreeRow(const TreeRow& p_to_copy);
    // assignment by value (see copyFrom())
    TreeRow& operator=(const TreeRow p_to_copy);
    // assignment by reference (see copyFrom())
    TreeRow& operator=(const TreeRow& p_to_copy);
    // copies the members of another row, except the timer and the debug flag
    void copyFrom(const TreeRow& p_to_copy);

    // makes the row ignore the focus events (see FocusEventsBlocker)
    void blockFocusEvents();
    // after a text edit: repaints the tree, refreshes the right-hand panels and takes the focus
    void performPostUpdate();
    // after a save from the Edit tab: same, but keeps the edit widget, the current tab and the focus
    void performPostEditorSave();
    // refreshes the right-hand panels from this row
    /// sends this row's HTML / edit widget / focused vertex to the right-hand panels (as a click on the row does)
    void emitSignals();
    // unlinks the row and its Interp from each other
    void deParentTarget();

    // paints the row: icons, text, drag markers and separator line
    virtual void paintEvent(QPaintEvent* p_event);
    // does nothing except a debug message
    virtual void resizeEvent(QResizeEvent *p_event);
    // goes to the target, unless its Interp handles the double click itself
    virtual void mouseDoubleClickEvent(QMouseEvent *p_event);
    // on the open/close icon: opens or closes the row; elsewhere: starts the drag timer
    virtual void mousePressEvent(QMouseEvent *p_event);
    // stops the drag timer and refreshes the right-hand panels
    virtual void mouseReleaseEvent(QMouseEvent *p_event);
    // removes the background marking the row that has the focus
    virtual void focusOutEvent(QFocusEvent *p_event);
    // shows the background marking the row that has the focus
    virtual void focusInEvent(QFocusEvent *p_event);
    // builds and opens the context menu of the row
    virtual void contextMenuEvent(QContextMenuEvent *p_event);

    // accepts any drag entering the row
    virtual void dragEnterEvent(QDragEnterEvent *p_event);
    // sets the drag markers according to the position of the mouse: top, bottom or whole row
    virtual void dragMoveEvent(QDragMoveEvent *p_event);
    // removes the drag markers
    virtual void dragLeaveEvent(QDragLeaveEvent *p_event);
    // performs the drop: file import, merge, move or link, at the place shown by the drag markers
    virtual void dropEvent(QDropEvent *p_event);

    // accepts drops again (they are refused by a row while it is being dragged)
    void restore_acept_drops();
    // the item to go to from this row (decided by the Interp of the target)
    M1Store::Item_lv2* where_to_go();
    // virtual void mouseMoveEvent(QMouseEvent *p_event);

    // void deleteProxy();
    // void invalidateProxy();
    // debug description of the row: its edge and its target
    QString dbgOneLiner() const;
public slots:
    // mouse button held long enough: starts the drag
    void handleMouseHold();
signals:
    // asks the tree to go to a vertex (nullptr: only rebuild the tree)
    void gotoVertex(M1Store::Item_lv2* p_new_vertex, M1UI::TreeRow* p_sender);
    // HTML to be displayed in the right-hand panel
    void emitHtml(const QString& p_html);
    // edit widget to be displayed in the Edit tab
    void emitEdit(QWidget *p_edit_widget);
    // vertex whose fields are to be displayed in the fields tab
    void emitFocusedVertex(M1Store::Item_lv2* p_vertex);
};

/**
 * @brief Drag & Drop operation started from a tree row
 *
 * A QDrag that makes the tree accept drops again when it ends (see TreeDisplay::restoreAcceptDrop()). Its data (ItemID of the
 * target, ItemID of the dragged edge) are set by TreeRow::initiateDrag().
 *
 * @par Associated type (gen_graph_init.py)
 * none (user interface helper, not an Interp)
 *
 * @par TEI XML tag
 * none
 */
class Drag : public QDrag{
private:
    M1UI::TreeDisplay* m_td_parent;
public:
    Drag(TreeRow* p_source, M1UI::TreeDisplay* p_td_parent) : QDrag(p_source){m_td_parent = p_td_parent;}
    virtual ~Drag();
};

} // namespace M1UI

namespace M1MidPlane{

/**
 * @brief Base class of the Interps: how an item of the graph is displayed, edited and exported, according to its type
 *
 * One Interp at most exists per item: getInterp() creates it on first use and keeps it in a map. The class is the first one
 * whose getOneIfMatch() accepts the item, in the order given in getInterp(); hence the most specific classes come first.
 *
 * Subclasses override the virtual methods they need: text and icons in the tree (inTreeDisplayText(), edgeIcon(),
 * vertexIcon()), HTML (getHtmlVirtual()), text used by the enclosing Interp (baseText()), edit widget (get_edit_widget()),
 * TEI XML (getTEIXMLVirtual()), context menu (addContextActions()). The versions of this class are generic: label of the item,
 * icon of its type, plain text edit of the label, no TEI XML.
 *
 * @par Associated type (gen_graph_init.py)
 * none in particular: used as is for the items no subclass accepts (folders `FOLDR`, chapters `TXTCH`, type
 * nodes, full edges other than `OCCUR`, ...)
 *
 * @par TEI XML tag
 * none (getTEIXML() returns "" unless a subclass overrides getTEIXMLVirtual())
 */
class Interp : public QObject{
    friend class SlokaInterp;
    friend class OccurInterp;
    friend class WfWUnit;
    friend class HighlightInterp;
    Q_OBJECT
public:
    /**
     * @brief Adds context menu actions for an item, whatever its Interp class (see registerContextActions())
     *
     * Parameters: the menu, the Interp of the clicked row's target, the tree the menu was opened from (parent of the
     * dialogs; its main window is refreshed after a change of the graph)
     */
    using ContextActionProvider = std::function<void(QMenu&, const std::shared_ptr<Interp>&, M1UI::TreeDisplay*)>;
    /// (file xml:id, TEI document) pairs: the lexicon files of a work (see getTEIXML())
    using TEIFileList = QList<QPair<QString, QString>>;
private:
    // the Interp cache: one Interp per item, by ItemID
    static std::map<M1Env::ItemID, std::shared_ptr<Interp>> cm_interp_map;
    // the registered providers of context menu actions
    /// see registerContextActions()
    static std::vector<ContextActionProvider> cm_context_action_providers;

    // text area of the default edit widget (see get_edit_widget())
    QTextEdit* m_text_edit = nullptr;

    // last debug description, for the message written by the destructor
    QString m_dbgOneLinerCache;
protected:
    // the last tree row created for this Interp (nullptr if none)
    M1UI::TreeRow* m_tree_row = nullptr;
    // the item this Interp stands for
    M1Store::Item_lv2* m_myself  = nullptr;
    // HTML page template, loaded by init(); %1 = the content
    static QString cm_html_template;

    // creates an empty Interp (no item)
    Interp();
    // creates the Interp of an item (use getInterp() instead, which goes through the cache)
    Interp(M1Store::Item_lv2* p_myself);
    // currently does nothing
    void invalidateCache();

    // technical HTML section: the item (or the value of the field)
    QString base_html_fragment();
    // technical HTML section: the edge leading to the item
    QString base_edge_html_fragment(const M1Store::Item_lv2* p_edge);

    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
    // name of the class, for debug displays
    virtual QString className() {return "BaseInterp";}
    // HTML content specific to the class (here: none), or a URL to be displayed as is
    virtual QString getHtmlVirtual();
    // debug description: class name and item
    virtual QString dbgOneLinerVirtual();

    // what getTEIXML() returns: the fragment, or a whole file for the texts
    virtual QString teiDocument(QStringList& p_warnings);
    // the lexicon files returned by getTEIXML() (here: none, see WorkInterp)
    virtual TEIFileList teiLexiconFiles();
    // TEI XML fragment specific to the class (here: none)
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public:
    // initializes the cache, the HTML template and the function-specific modules
    static void init();
    // tasks to be run once at startup, before the UI is built
    static void startupTasks();
    // calls invalidateCache() on all the Interps of the cache
    static void invalidateAllCaches();
    // the Interp of an item: from the cache, or created with the appropriate class
    static std::shared_ptr<Interp> getInterp(M1Store::Item_lv2* p_myself);
    // debug list of the contents of the Interp cache, as HTML or plain text
    static QString dbgMapContents(bool p_html);
    // full HTML page of an item, without the technical section
    static QString pageHtml(M1Store::Item_lv2* p_item);
    // removes from the cache the Interps used nowhere else
    static void garbageCollect();
    // empties the cache, except the Interps whose keepInCache() is true
    static void clearCache();
    // removes the Interp of an item from the cache (e.g. if its class may change)
    static void forget(M1Env::ItemID p_id);
    // registers a provider of context menu actions valid for several classes
    static void registerContextActions(ContextActionProvider p_provider);
    // adds the actions of an Interp, then those of the providers, to a context menu
    static void buildContextActions(QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree);

    // full HTML page of the item, technical section included (or the URL to be displayed)
    QString getHtml(const M1Store::Item_lv2* p_edge);
    // TEI XML of the item (a whole file for a text), with the lexicon files of a work on request
    QString getTEIXML(const bool p_with_lexicon = false, TEIFileList* p_lexicon_files = nullptr, QStringList* p_warnings = nullptr);
    // TEI XML fragment of the item, to be inserted in a larger document
    /// the node as an XML fragment, whatever its class: public access to getTEIXMLVirtual(), as getHtml() for getHtmlVirtual()
    QString getTEIXMLFragment(const int p_indent = 0){return getTEIXMLVirtual(p_indent);}
    // technical HTML section: class, edge and item
    QString debugHtml(const M1Store::Item_lv2* p_edge);

    // sets the tree row of this Interp (nullptr: none)
    void setParent(M1UI::TreeRow* p_tree_row){m_tree_row = p_tree_row;}
    // true if there is no item
    bool isEmpty(){return m_myself == nullptr;}
    // the item this Interp stands for
    M1Store::Item_lv2* myself(){return m_myself;}

    // adds the context menu actions specific to the class (here: none)
    /// context menu actions specific to this Interp (added after the generic ones, before those of registerContextActions())
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){}
    // reaction to a double click (here: none, the row goes to the vertex)
    /// double click on a tree row of this Interp: true if handled here (the row then does not navigate to the vertex)
    virtual bool doubleClicked(){return false;}
    // whether the Interp must stay in the cache (here: no)
    /// true: this Interp must survive clearCache() and garbageCollect() (e.g. while it awaits a network answer)
    virtual bool keepInCache(){return false;}

    // reaction to a click on an internal link of the HTML (here: none)
    virtual bool internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html);

    // widget of the Edit tab (here: a text area for the label, and a Save button)
    virtual QWidget *get_edit_widget();
    // whether the open/close icon is displayed in the tree (here: yes)
    virtual bool displayOpenClose(){ return true; }
    // text displayed in the tree (here: the label)
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    // icon of the edge in the tree (here: that of its type)
    virtual QIcon* edgeIcon(const M1Store::Item_lv2* p_edge);
    // icon of the item in the tree (here: that of its type)
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge);
    // creates a new vertex labeled "New", linked to the item by a new edge
    virtual void createDescendant(M1Store::SpecialItem* p_new_edge_type, M1Store::SpecialItem* p_new_vertex_type, M1Store::InsertionPoint p_where);
    // the item to go to from a row of this Interp (here: the item itself)
    virtual M1Store::Item_lv2* where_to_go(const M1Store::Item_lv2* p_edge);
    // text used by the Interps that contain this one (here: "Base: " and the label)
    virtual QString baseText(){return QString("Base: ") + m_myself->text();}
    // same with additional marks, e.g. section numbers (here: identical to baseText())
    virtual QString baseTextPlus(){return baseText();}

    // debug description of the Interp (also kept for the destructor)
    QString dbgOneLiner(){
        m_dbgOneLinerCache = dbgOneLinerVirtual();
        return m_dbgOneLinerCache;
    }
    // destructor (only writes a debug message)
    ~Interp();
public slots:
    // Save button of the default edit widget: writes the text into the item
    void save_text_edit();
};

/**
 * @brief Interp of the fields: simple edges and simple vertices
 *
 * Shown in the tree as "[type] value", with icons of its own and no open/close mark. No HTML of its own.
 *
 * @par Associated type (gen_graph_init.py)
 * any: chosen because the item is a simple edge or a simple vertex, whatever its field type (`TEXID`,
 * `PCTLF`, `PERFN`, ...)
 *
 * @par TEI XML tag
 * none of its own. The fields holding TEI attributes (`TETYP`, `TEINA`, `TEREF`, `TEIID`, ...) are written by the
 * Interp of the node they belong to, see TEI_Container::teiAttributes()
 */
class FieldInterp : public Interp{
    Q_OBJECT
public:
    static FieldInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    FieldInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "FieldInterp";}
    virtual QIcon* edgeIcon(const M1Store::Item_lv2* p_edge);
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    virtual bool displayOpenClose(){ return false; }
    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    // virtual void paintEvent(QPaintEvent* p_event);
};

/**
 * @brief Interp of the dustbin
 *
 * Shown in the tree as "[n] Dustbin", n being the number of items in it (live edges other than `AUTO_` and `BLNGS`), with an
 * icon of its own.
 *
 * @par Associated type (gen_graph_init.py)
 * `DSTBN` (DUSTBIN_SIID): the special vertex itself, not the items of that type
 *
 * @par TEI XML tag
 * none
 */
class DustbinInterp : public Interp{
    Q_OBJECT
private:
    static QIcon cm_dustbin_icon;
public:
    static DustbinInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    DustbinInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "DustbinInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr){return &cm_dustbin_icon;}
    // virtual QString getHtmlVirtual();
    // virtual QString baseText();
};

class TextInterp;
class TEI_Container;
class LexiconEntryInterp;

/**
 * @brief Interp of the works: a set of texts sharing the same lexicon
 *
 * Shown in the tree as "[Author(s)] Title — Subtitle", like the texts (see TextInterp). Gives access to the texts of the work
 * (texts()) and generates its lexicon files (teiLexiconFiles()). Context menu: new text, author, TEI XML export with or without
 * lexicon.
 *
 * @par Associated type (gen_graph_init.py)
 * `WORKS` (WORKS_SIID), full vertex
 *
 * @par TEI XML tag
 * `<biblStruct>` / `<monogr>` of the header (title with the composite key of the work in `@xml:id`, subtitle, authors)
 */
class WorkInterp : public Interp{
    Q_OBJECT
public:
    static WorkInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    WorkInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "WorkInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    QList<std::shared_ptr<TextInterp>> texts() const;
protected:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    virtual TEIFileList teiLexiconFiles();
public:
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree);
};

/**
 * @brief Interp of the texts: one text, i.e. one TEI file, usually part of a work
 *
 * Shown in the tree as "[Author(s)] Title — Subtitle"; the authors are those of the text or, failing that, those of its work.
 * HTML: titles, authors and the whole text. Context menu: new `<div>`, TEI XML export.
 *
 * getTEIXML() gives a whole file, ready to be imported again: header (titles, authors, work, lists defining the keys used),
 * then `<front>`, `<body>` and `<back>`; getTEIXMLVirtual() only gives the content of the text.
 *
 * @par Associated type (gen_graph_init.py)
 * `TEXT_` (TEXT_SIID), full vertex. The chat logs, also typed `AICHL`, have a subclass (ChatLogInterp)
 *
 * @par TEI XML tag
 * `<TEI>`: `<teiHeader>` and `<text>`. The node itself is the main `<title>` of `<titleStmt>`, whose `@xml:id` is the
 * composite key of the text
 */
class TextInterp : public Interp{
    Q_OBJECT
private:
    std::vector<std::shared_ptr<Interp>> m_para_list;
    bool m_initialized = false;

    void initialize();
    QString authorText() const;
public:
    static QString authorsOf(const M1Store::Item_lv2* p_item);
    static QString subtitleOf(const M1Store::Item_lv2* p_item);
    static QString titleWithSubtitle(const M1Store::Item_lv2* p_item);
    static TextInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TextInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TextInterp";}
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree);
    // virtual QIcon* edgeIcon(const M1Store::Item_lv2* p_edge);
    // virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    // virtual bool displayOpenClose(){ return false; }
    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    // virtual void paintEvent(QPaintEvent* p_event);
    static QString otherDefinitionsTEIXML(const QString& p_defined, const QList<const M1Store::Item_lv2*>& p_owners,
                                          const QList<std::shared_ptr<TEI_Container>>& p_nodes, const int p_indent);
    QList<std::shared_ptr<LexiconEntryInterp>> lexiconEntries() const;
protected:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    virtual QString teiDocument(QStringList& p_warnings);
private:
    QString teiTextContent(const int p_indent) const;
};

/**
 * @brief Interp of the role folders: a person or organization in a given role (translator, commentator, ...)
 *
 * Stands between a text and its author. Shown in the tree with the icon and text of the person or organization it belongs to
 * (`BLNGS` edge, mandatory), followed by the role in parentheses.
 *
 * @par Associated type (gen_graph_init.py)
 * `RLFLD` (ROLE_FLDR_SIID), full vertex
 *
 * @par TEI XML tag
 * `<author>` / `<persName>` with its role, in the Bhagavad Gita files (import only, see TEIInterface::loadTei1())
 */
class RoleInterp : public Interp{
    Q_OBJECT
private:
    std::shared_ptr<Interp> m_author;

//    M1Store::Item_lv2* getlUtimateTarget(const M1Store::Item_lv2* p_edge);
public:
    static RoleInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    RoleInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "RoleInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
};

/**
 * @brief Interp of the word-for-word (WfW) translation units of a sloka
 *
 * A word or compound of the sloka, with its transliteration (`TRSLF`) and translation (`WFTRN`, alternatives separated by "|")
 * fields and the word forms it is made of (`OWNS` edges to `OCCUR` edges).
 * HTML: table row(s) of the translation, followed by the grammatical analysis of the forms.
 *
 * @par Associated type (gen_graph_init.py)
 * `TRLUN` (TEXT_WFW_UNIT_SIID), full vertex
 *
 * @par TEI XML tag
 * `<seg type="wfw-unit">` of the Bhagavad Gita files (import only, see TEIInterface::loadTei1())
 */
class WfWUnit : public Interp{
    Q_OBJECT
public:
    std::vector<std::shared_ptr<Interp>> m_forms_list;
public:
    static WfWUnit* getOneIfMatch(M1Store::Item_lv2* p_myself);

    WfWUnit(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "WfWUnit";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the links to web pages
 *
 * The label of the node is the URL. It is returned as is instead of HTML, which makes the browser panel display the page itself
 * (see Interp::getHtml()).
 *
 * @par Associated type (gen_graph_init.py)
 * `URLNK` (TEXT_URL_LINK_SIID), full vertex. The Contact IDs that are URLs are also typed `URLNK` but have
 * their own class (ContactIdInterp)
 *
 * @par TEI XML tag
 * none
 */
class UrlInterp : public Interp{
    Q_OBJECT
public:
    static UrlInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    UrlInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "UrlInterp";}
    // virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the occurrences of a word form in a text
 *
 * An edge, not a vertex: it leads from the text to the word form. Its fields adapt the form to its place in the text:
 * capitalization (`CAPTL`), punctuation before and after (`PCTLF`, `PCTRT`), Stephanus section starting there (`STPSC`, shown by
 * baseTextPlus()). A click on its row leads to the word form.
 *
 * @par Associated type (gen_graph_init.py)
 * `OCCUR` (OCCUR_SIID), full edge
 *
 * @par TEI XML tag
 * none
 */
class OccurInterp : public Interp{
    Q_OBJECT
private:
    std::shared_ptr<Interp> m_target;
    bool m_is_capitalized = false;
    QString m_capitalized_fld;
    QString m_punct_left;
    QString m_punct_right;
public:
    static OccurInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    OccurInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "OccurInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual M1Store::Item_lv2* where_to_go(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
    virtual QString baseTextPlus();
};

/**
 * @brief Interp of the lemmas (dictionary forms of the words)
 *
 * Shown in the tree as "lemma [part of speech]". The part of speech comes from the `NLPOS` node the lemma is linked to (`_ISA_`
 * edge) or, failing that, from its `WFPOS` field.
 *
 * @par Associated type (gen_graph_init.py)
 * `LEMMA` (LEMMA_SIID), full vertex
 *
 * @par TEI XML tag
 * `<form type="lemma">` of the `<entryFree>` elements, or `@lemma` of `<interp type="morphology">`, in the Bhagavad
 * Gita files (import only, see TEIInterface::loadTei1())
 */
class LemmaInterp : public Interp{
    Q_OBJECT
public:
    QString m_pos;
public:
    static LemmaInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    LemmaInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "LemmaInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
};

/**
 * @brief Interp of the word forms (inflected forms), linked to their lemma
 *
 * Shown in the tree as "form ← lemma [part of speech]". HTML: the same, followed by the grammatical values of the form (`GRATV`
 * nodes it is linked to by `_ISA_` edges).
 *
 * @par Associated type (gen_graph_init.py)
 * `WFFRM` (TEXT_WFW_FORM_SIID), full vertex
 *
 * @par TEI XML tag
 * `<form type="inflected">` of the `<entryFree>` elements, or `<interp type="morphology">`, in the Bhagavad Gita
 * files (import only, see TEIInterface::loadTei1())
 */
class FormInterp : public Interp{
    Q_OBJECT
private:
    std::shared_ptr<Interp> m_lemma;
public:
    static FormInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    FormInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "FormInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
};

/**
 * @brief Interp of the translations and commentaries (bhashyas) of a sloka
 *
 * The label of the node is the text. Shown with its author(s) (one or two, see RoleInterp) and its language (`TXLNG` field).
 *
 * @par Associated type (gen_graph_init.py)
 * `SLTRN` (TEXT_SLOKA_TRANSLATION_SIID) or `SLBHS` (TEXT_SLOKA_BHASHYA_SIID), full vertices
 *
 * @par TEI XML tag
 * `<div4 type="translation">` or `<div4 type="commentary">` of the Bhagavad Gita files (import only, see
 * TEIInterface::loadTei1())
 */
class TranslationBhashya : public Interp{
    Q_OBJECT
private:
    QString m_language;
    std::shared_ptr<Interp> m_author_1 = nullptr; // RoleInterp both
    std::shared_ptr<Interp> m_author_2 = nullptr;
public:
    static TranslationBhashya* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TranslationBhashya(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TranslationBhashya";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the slokas (verses) of the Bhagavad Gita
 *
 * Shown in the tree as "[chapter.sloka] Sanskrit text (transliteration)". HTML: the text, its transliteration (IAST), the
 * word-for-word analysis (WfWUnit), the translations and commentaries (TranslationBhashya) and the grammar of the words.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXSLK` (SLOKA_SIID), full vertex. Also reads the nodes it owns: `SLKLN` (Sanskrit text), `SLTRL`
 * (transliteration), `TRLUN`, `SLTRN`, `SLBHS`
 *
 * @par TEI XML tag
 * `<div2>` of the Bhagavad Gita files, with its `<l>` and `<seg type="transliteration">` (import only, see
 * TEIInterface::loadTei1())
 */
class SlokaInterp : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    int m_chapter_num;
    int m_sloka_num;

    QString m_sk;
    QString m_iast;

    std::vector<std::shared_ptr<Interp>> m_translations_list;
    std::vector<std::shared_ptr<Interp>> m_bhashya_list;
    std::vector<std::shared_ptr<Interp>> m_wfw_list;

    void initialize();
public:
    static SlokaInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    SlokaInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "SlokaInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the sentences of a text stored word by word
 *
 * The sentence holds no text: it points to its first and last occurrences (`C2OBG` and `C2OEN` edges), and the words are those
 * found from one to the other. Shown in the tree as "S(number): first word ... last word"; HTML: the whole sentence.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXSNT` (TEXT_SENTENCE_SIID), full vertex
 *
 * @par TEI XML tag
 * none (these texts are imported from JSON)
 */
class SentenceInterp : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    int m_book_num;
    int m_sentence_num;

    QString m_text;

    std::shared_ptr<Interp> m_word_begin_occ = nullptr;
    std::shared_ptr<Interp> m_word_end_occ = nullptr;

    std::vector<std::shared_ptr<Interp>> m_occ_list;

    void initialize();
public:
    static SentenceInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);
    static QString occur_to_text(const M1Store::Item_lv2* p_edge){ return "";}

    SentenceInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "SentenceInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    // virtual QWidget* get_edit_widget();
};

/**
 * @brief Interp of the highlights: passages marked by the user, in one or more versions of a text
 *
 * Belongs to a category (HighlightCategory, `_ISA_` edge) and owns one chunk per version of the text (HighlightChunkInterp).
 * HTML: the category, then the passage in each version.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXHLT` (TEXT_HIGHLIGHT_SIID), full vertex
 *
 * @par TEI XML tag
 * none: highlights are m1 annotations and are not exported
 */
class HighlightInterp : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    std::shared_ptr<Interp> m_category;
    std::vector<std::shared_ptr<Interp>> m_chunk_list;

    void initialize();
public:
    static HighlightInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    HighlightInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "HighlightInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
};

/**
 * @brief Interp of the highlight chunks: the highlighted passage in one version of the text
 *
 * The label of the node is the name of the version. The words are the occurrences (`OCCUR` edges) it is linked to by `OWNS` edges.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXHCK` (TEXT_HIGHLIGHT_CHUNK_SIID), full vertex
 *
 * @par TEI XML tag
 * none: highlights are m1 annotations and are not exported
 */
class HighlightChunkInterp : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    std::vector<std::shared_ptr<Interp>> m_occ_list;

    void initialize();
public:
    static HighlightChunkInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    HighlightChunkInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "HighlightChunkInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the highlight categories: a name and a color
 *
 * The color is in the `HLCLR` field. HTML: the name of the category on a background of that color.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXHLC` (TEXT_HIGHLIGHT_CAT_SIID), full vertex
 *
 * @par TEI XML tag
 * none: highlights are m1 annotations and are not exported
 */
class HighlightCategory : public Interp{
    Q_OBJECT
private:
    QString m_color;
public:
    static HighlightCategory* getOneIfMatch(M1Store::Item_lv2* p_myself);

    HighlightCategory(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "HighlightCategory";}
    // virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the Stephanus sections (standard references to the works of Plato, e.g. 327a)
 *
 * HTML: the section in each version of the text, extended to whole sentences. Edit widget: the versions (Greek, Jowett, Shorey)
 * side by side in a PassagesPanel, where passages can be highlighted.
 *
 * @par Associated type (gen_graph_init.py)
 * `STPSC` (STEPHANUS_SIID), full vertex
 *
 * @par TEI XML tag
 * none (these texts are imported from JSON)
 */
class StephanusSectionInterp : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    // text version --> list of occ
    std::map<QString, std::vector<std::shared_ptr<Interp>>> m_occ_map;

    void initialize();
public:
    static StephanusSectionInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    StephanusSectionInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "StephanusSectionInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QWidget* get_edit_widget();
};

/**
 * @brief One entry of the phone country codes list (loaded at startup from STORE_DATA_PATH/COUNTRY_CODES_FILE)
 *
 * Countries sharing a dialing code are grouped in one entry, so that a code always corresponds to a single entry of the list.
 *
 * @par Associated type (gen_graph_init.py)
 * none (data structure, not an Interp). The code is stored in the `PHNCC` field of the phone numbers
 *
 * @par TEI XML tag
 * none
 */
struct PhoneCountryCode{
    QString m_code;     ///< dialing code, e.g. "+33" (value stored in PHNCC fields)
    QString m_label;    ///< country name(s) sharing that code, e.g. "France" or "Kazakhstan, Russia"
};

/**
 * @brief Interp of the Contact IDs: e-mail addresses, phone numbers, Discord IDs and social media URLs
 *
 * Each node has a subtype (see subtypes()). Phone numbers are shown with their country code (`PHNCC`) and messaging apps
 * (`MSGLK`). URL subtypes are also typed `URLNK` and behave like UrlInterp (displayed in the browser panel).
 *
 * @par Associated type (gen_graph_init.py)
 * `CTCID` (CONTACT_ID_SIID), full vertex, through its subtypes: `EMLCI`, `PHNCI`, `DCDCI`, `FBKCI`, `SCTCI`,
 * `ISTCI`, `WCTCI`, `LKNCI`, `TWTCI`, `YTBCI`, `SCKCI`
 *
 * @par TEI XML tag
 * none: Contact IDs are never exported
 */
class ContactIdInterp : public Interp{
    Q_OBJECT
private:
    static QList<PhoneCountryCode> cm_country_codes;
public:
    static void loadCountryCodes();
    static const QList<PhoneCountryCode>& countryCodes(){return cm_country_codes;}
    static const QList<std::pair<M1Env::SpecialItemID, QString>>& subtypes();
    static bool isUrlSubtype(const M1Env::SpecialItemID p_subtype);
    static M1Env::SpecialItemID subtypeOf(const M1Store::Item_lv2* p_contact);
    static QString subtypeLabel(const M1Env::SpecialItemID p_subtype);

    static ContactIdInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    ContactIdInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "ContactIdInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Base of the Interps for nodes owning Contact IDs: persons and organizations
 *
 * Supplies the Contact ID part of their edit form (list, addition, deletion, saving) and of their HTML.
 *
 * @par Associated type (gen_graph_init.py)
 * none of its own: see PersonInterp (`PERSN`) and OrgInterp (`ORGN_`). The Contact IDs owned are `CTCID` nodes
 *
 * @par TEI XML tag
 * none: Contact IDs are never exported
 */
class ContactOwnerInterp : public Interp{
    Q_OBJECT
private:
    /// widgets of one contact ID row of the edit form
    struct ContactRow{
        M1Store::Item_lv2* m_contact = nullptr;
        M1Store::Item_lv2* m_edge = nullptr;     ///< OWNS edge from this node to the contact
        QLineEdit* m_value = nullptr;
        QComboBox* m_country = nullptr;          ///< phone numbers only
        QList<QCheckBox*> m_msg_links;           ///< phone numbers only (W, T, S, V)
    };

    QVBoxLayout* m_contacts_layout = nullptr;
    QComboBox* m_new_contact_type = nullptr;
    std::vector<ContactRow> m_contact_rows;

    void populateContacts();
    void refreshTree();
protected:
    QPointer<QWidget> m_form;                    ///< the edit form (set by get_edit_widget() before contactsBox())

    ContactOwnerInterp(M1Store::Item_lv2* p_myself);
    QWidget* contactsBox();
    void saveContactRows();
    QString contactsHtml() const;
public slots:
    void add_contact();
    void delete_contact(M1Store::Item_lv2* p_edge);
};

/**
 * @brief Interp of the persons: names, dates and Contact IDs
 *
 * Name fields: `PERHN`, `PERFN`, `PERMN`, `PERRN`, `PERPN`, `PERNN`, `PERLN`, `PERGN`, `PERTB`, `PERAL`, `PERTL`; birth and death
 * dates: `PERBN`, `PERDN`; key: `NMTMK`. Alternate names are other `PERSN` nodes, linked by `EQV_1`.
 * The edit form has a short mode (first, middle and last names) and a full mode.
 *
 * @par Associated type (gen_graph_init.py)
 * `PERSN` (PERS_TYPE_SIID), full vertex
 *
 * @par TEI XML tag
 * `<person>` of the header `<listPerson>`, with its `<persName>`, `<birth>` and `<death>`. Contact IDs are not exported
 */
class PersonInterp : public ContactOwnerInterp{
    Q_OBJECT
private:
    QLineEdit* m_label_edit = nullptr;
    QList<std::pair<M1Env::SpecialItemID, QLineEdit*>> m_name_edits;
    QFormLayout* m_names_layout = nullptr;
    QList<QWidget*> m_full_only_edits;           ///< edits hidden in "short" mode (all but first/middle/last names)
    QPushButton* m_mode_btn = nullptr;
    static bool cm_full_mode;                    ///< last mode chosen (short/full), shared by all person forms

    QString namesText() const{return namesText(m_myself);}
    static QString localizedDates(const QString& p_text);
    static QString persNameTEIXML(const M1Store::Item_lv2* p_person, const QString& p_attributes);
public:
    static QString namesText(const M1Store::Item_lv2* p_person);
    static QString shortName(const M1Store::Item_lv2* p_person);
    static PersonInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    PersonInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "PersonInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QWidget* get_edit_widget();
    QString personTEIXML(const QString& p_key, const QString& p_type, const int p_indent) const;
protected:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public slots:
    void save_person();
    void toggle_mode(bool p_full);
};

/**
 * @brief Interp of the organizations: name, description, dates, sub-organizations and Contact IDs
 *
 * Name = label of the node, key (`NMTMK`), type (`TETYP`), role (`ORGRL`), description (`ORGDS`), foundation / dissolution dates
 * (`ORGFD`, `ORGDD`), location (`ORGLC`), identifier (`ORGID`), note (`ORGNT`), and owned Contact IDs.
 * - sub-organizations: `ORGN_` nodes owned (`OWNS`) by the organization, at any depth
 * - alternate names: `ORGN_` nodes without key, linked by `EQV_1` (as for persons): label = the name, `TETYP` = `@type`,
 *   `TELNG` = `@xml:lang`
 *
 * @par Associated type (gen_graph_init.py)
 * `ORGN_` (ORG_TYPE_SIID), full vertex
 *
 * @par TEI XML tag
 * `<org>` of the header `<listOrg>`, sub-organizations included (nested `<org>`). Contact IDs are not exported
 */
class OrgInterp : public ContactOwnerInterp{
    Q_OBJECT
private:
    QLineEdit* m_label_edit = nullptr;
    QList<std::pair<M1Env::SpecialItemID, QLineEdit*>> m_line_edits;
    QList<std::pair<M1Env::SpecialItemID, QPlainTextEdit*>> m_text_edits;
public:
    static OrgInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);
    static QString displayName(const M1Store::Item_lv2* p_org);
    static QList<M1Store::Item_lv2*> subOrgs(const M1Store::Item_lv2* p_org);
    static QList<M1Store::Item_lv2*> alternateNames(const M1Store::Item_lv2* p_org);
    static M1Store::Item_lv2* topOrg(M1Store::Item_lv2* p_org);

    OrgInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "OrgInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QWidget* get_edit_widget();
    QString orgTEIXML(const QHash<M1Env::ItemID, QString>& p_keys, const int p_indent, QSet<M1Env::ItemID>& p_visited) const;
protected:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public slots:
    void save_org();
};

/**
 * @brief Interp of the lexicon folders: the entries of one category in the lexicon of a work
 *
 * Shown in the tree as "category [folder label] (number of entries)". HTML: table of the entries in key order, with their number
 * of occurrences and the beginning of their first definition.
 *
 * @par Associated type (gen_graph_init.py)
 * `LEXFL` (LEXICON_FOLDR_SIID), full vertex
 *
 * @par TEI XML tag
 * none of its own. Its category is the `@type` of the entries and of the header lists (`<list type="...">`)
 */
class LexiconFolderInterp : public Interp{
    Q_OBJECT
private:
    QList<M1Store::Item_lv2*> entries() const;
public:
    static LexiconFolderInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);
    static QString categoryLabel(const QString& p_folder_label);

    LexiconFolderInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "LexiconFolderInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the lexicon entries: a term, person, place, ... of a work, with its definitions and occurrences
 *
 * HTML, as in a dictionary: headword, category, language, key (`NMTMK`), numbered senses (`LXSNS` nodes it owns), then the
 * paragraphs where it occurs (`OCCLX` edges), ten at a time. Edit form: label and text of the senses; senses can be added at the
 * bottom of the list or deleted, with renumbering. The entry may own a person (`PERSN`) or an organization (`ORGN_`).
 *
 * @par Associated type (gen_graph_init.py)
 * `LEXEY` (LEXICON_ENTRY_SIID), full vertex. Its senses are `LXSNS` nodes, which have no Interp class of their own
 *
 * @par TEI XML tag
 * `<entry>` of a `<div type="lexicon">`, with one `<sense>` per definition. In the header of the texts, its key is
 * defined by a `<person>`, an `<org>`, or a `<term>` or `<name>` in a `<list>` (see headerListsTEIXML())
 */
class LexiconEntryInterp : public Interp{
    Q_OBJECT
private:
    /// widgets of one sense row of the edit form
    struct SenseRow{
        M1Store::Item_lv2* m_sense = nullptr;
        M1Store::Item_lv2* m_edge = nullptr;     ///< OWNS edge from this entry to the sense
        QPlainTextEdit* m_text = nullptr;
    };

    QPointer<QWidget> m_form;
    QPlainTextEdit* m_label_edit = nullptr;
    QVBoxLayout* m_senses_layout = nullptr;
    std::vector<SenseRow> m_sense_rows;

    QList<M1Store::Item_lv2*> senseEdges() const;
    struct OccurrenceParagraph{
        M1Store::Item_lv2* m_paragraph = nullptr;   ///< paragraph (or closest non-chunk container) holding the occurrence(s)
        M1Store::Item_lv2* m_div = nullptr;         ///< enclosing <div> (nullptr if none)
        M1Store::Item_lv2* m_text = nullptr;        ///< text the paragraph belongs to (nullptr if none)
        QSet<M1Env::ItemID> m_chunks;               ///< occurrence chunks within it
    };
    QList<OccurrenceParagraph> occurrenceParagraphs() const;
    /// occurrence paragraphs computed by the last getHtmlVirtual(), reused by the "Next 10 occurrences" pages
    QList<OccurrenceParagraph> m_occurrence_paragraphs;
    void populateSenses();
    void saveSenseRows();
    void refreshTree();
public:
    static LexiconEntryInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    /// number of occurrence paragraphs displayed at a time on the entry's page
    static constexpr int OCCURRENCE_PAGE = 10;

    LexiconEntryInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "LexiconEntryInterp";}
    virtual QString getHtmlVirtual();
    QString occurrencesHtml(int p_start);
    virtual bool internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html);
    virtual QWidget* get_edit_widget();
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree);

    QString entryTEIXML(const int p_n, const QString* p_source = nullptr) const;
    QStringList senseSources() const;
    QString category() const;
    QString lemma() const;
    M1Store::Item_lv2* ownedOfType(const M1Env::SpecialItemID p_type) const;
    static QString headerListsTEIXML(const QList<std::shared_ptr<LexiconEntryInterp>>& p_entries, const int p_indent);
protected:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public slots:
    void save_entry();
    void add_sense();
    void delete_sense(M1Store::Item_lv2* p_edge);
};

/**
 * @brief Abstract base of the Interps of the TEI body nodes: an element and its content
 *
 * Reads the heading and the other descendants of the node (`OWNS` edges, see initialize()) and joins their HTML, with the spacing
 * and punctuation held by their `PCTLF` and `PCTRT` fields (baseText()). Also supplies the rich text editor (get_edit_widget(),
 * buildTextDoc()) and the TEI XML of the element with its whole subtree (getTEIXMLVirtual()), from which the subclasses only
 * have to give the tag (teiTag()) and, if needed, further attributes (teiAttributes()).
 *
 * @par Associated type (gen_graph_init.py)
 * none of its own: see its subclasses
 *
 * @par TEI XML tag
 * none of its own: the one given by teiTag(). Attributes: from the fields `TETYP`, `TEINA`, `TEPCL`, `TERND`, `TELVL`,
 * `TEWHN`, `TEUNT`, `TETGT`, `TELNG`, `TEREF`, and `TEIID` for the `@xml:id` of the elements having a GUID
 */
class TEI_Container : public Interp{
    Q_OBJECT
private:
    bool m_initialized = false;
    std::vector<std::shared_ptr<Interp>> m_descendant_list;
    std::shared_ptr<Interp> m_heading;
protected:
    void initialize();

    // TEI XML (see m1C_interp_tei_xml.cpp)
    virtual QString teiTag() const = 0;
    virtual QString teiAttributes() const;
    QString teiGuidAttribute() const;
    /// structural nodes hold no text of their own: even their chunk children (<head>, <lg>, ...) go on lines of their own
    virtual bool teiIsStructural() const {return false;}
    /// false for the children that are not part of the TEI text (e.g. headings generated by the importer)
    virtual bool teiExportsChild(const std::shared_ptr<TEI_Container>& p_child) const {return true;}
    QString teiContent(const int p_indent) const;
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public:
    TEI_Container(M1Store::Item_lv2* p_myself);
    /// block nodes are written on a line of their own; the others (chunks) are joined with their PCTLF/PCTRT fields
    virtual bool teiIsBlock() const {return true;}
    /// while one exists, the TEI XML is made without GUIDs nor generated keys (requests of the AI chats)
    class WithoutIds{
    public:
        WithoutIds(){cm_without_ids++;}
        ~WithoutIds(){cm_without_ids--;}
        WithoutIds(const WithoutIds&) = delete;
        WithoutIds& operator=(const WithoutIds&) = delete;
    };
    static inline int cm_without_ids = 0;
    /// (tag, @type, key, text) of the <name>/<term>/<author> chunks of the subtree having a key
    struct KeyedChunk{ QString m_tag; QString m_type; QString m_key; QString m_text; };
    void collectKeyedChunks(QList<KeyedChunk>& p_chunks) const;
    static QList<std::shared_ptr<TEI_Container>> teiChildren(const M1Store::Item_lv2* p_node);
    virtual void collectLexiconEntries(QList<std::shared_ptr<LexiconEntryInterp>>& p_entries, QSet<M1Env::ItemID>& p_ids) const;
    // virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    // virtual QString getHtmlVirtual();
    virtual QString baseText();
    QString get_heading(){return m_heading == nullptr ? "" : m_heading->baseText();}

    // rich text editor (see m1C_interp_tei_edit.cpp)
    virtual QWidget* get_edit_widget();
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    const std::vector<std::shared_ptr<Interp>>& descendants(){initialize(); return m_descendant_list;}
    std::shared_ptr<Interp> headingInterp(){initialize(); return m_heading;}
    /// forget the cached heading / descendants (after a structural change of the graph below this node)
    void resetStructure(){m_initialized = false; m_descendant_list.clear(); m_heading = nullptr;}
};

/**
 * @brief Interp of the text divisions: chapters, sections, chat cycles, questions, answers, front and back matter
 *
 * Shown in the tree with its heading. HTML: the heading in bold, then the content; questions, title pages and epigraphs have a
 * layout of their own. Context menu: new `<div>`, new `<p>`. The "Question:" / "Answer:" headings generated by the importer are
 * not exported.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXDIV` (TEXT_DIV_SIID), full vertex. The example cycles, also typed `CYCEX`, have a subclass
 * (ExampleCycleInterp)
 *
 * @par TEI XML tag
 * `<div>`, or the tag in the `TETAG` field: `<front>`, `<back>`, `<titlePage>`, `<docTitle>`, `<epigraph>`. Has a GUID
 */
class TEI_DivInterp : public TEI_Container{
    Q_OBJECT
private:
public:
    static TEI_DivInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_DivInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_DivInterp";}
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree);
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const;
    virtual bool teiIsStructural() const {return true;}
    virtual bool teiExportsChild(const std::shared_ptr<TEI_Container>& p_child) const;
};

/**
 * @brief Interp of the paragraphs
 *
 * The text is in the chunks it owns (TEI_ChunkInterp). Shown in the tree with the beginning of its text; HTML: a paragraph.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXTPR` (TEXT_PARA_SIID), full vertex
 *
 * @par TEI XML tag
 * `<p>`. Has a GUID
 */
class TEI_ParagraphInterp : public TEI_Container{
    Q_OBJECT
private:
public:
    static TEI_ParagraphInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_ParagraphInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_ParagraphInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "p";}
};

/**
 * @brief Interp of the text chunks: plain text, inline elements and a few block-level ones
 *
 * The tag is in the `TETAG` field and decides how the chunk is displayed (chunkTag()). Plain text is a chunk whose tag is
 * "Characters" and whose label is the text. The others hold sub-chunks, except those whose text is their label (`<ref>`,
 * `<author>`, `<date>`, ...). `<name>` and `<term>` are links to their lexicon entry (`OCCLY` edge, see lexiconEntryOf()).
 *
 * @par Associated type (gen_graph_init.py)
 * `TXTCK` (TEXT_CHUNK_SIID), full vertex
 *
 * @par TEI XML tag
 * that of the `TETAG` field (none for "Characters"):
 * - block-level (see isBlockLevel()): `<head>`, `<lg>`, `<l>`, `<cit>`, `<titlePart>`, `<byline>`, `<docAuthor>`, `<docDate>`,
 *   `<docEdition>`, `<docImprint>`
 * - inline: `<name>`, `<term>`, `<title>`, `<q>`, `<note>`, `<bibl>`, `<hi>`, `<foreign>`, `<span>`, `<formula>`, `<code>`,
 *   `<author>`, `<publisher>`, `<date>`, `<pubPlace>`, `<citedRange>`, `<biblScope>`, `<ref>`
 *
 * `<head>` and `<q>` have a GUID; `<name>`, `<term>` and `<author>` have their key in `@ref`
 */
class TEI_ChunkInterp : public TEI_Container{
    Q_OBJECT
private:
    QString m_chunk_tag;
public:
    static TEI_ChunkInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_ChunkInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_ChunkInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    const QString& chunkTag() const {return m_chunk_tag;}
    bool isBlockLevel() const;
    /// chunks rendered white on a dark background by baseText() (occurrences shown on a lexicon entry's page);
    /// set only for the duration of the rendering
    static QSet<M1Env::ItemID> cm_highlighted;
    static M1Store::Item_lv2* lexiconEntryOf(const M1Store::Item_lv2* p_chunk);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const;
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
public:
    virtual bool teiIsBlock() const {return false;}
    virtual void collectLexiconEntries(QList<std::shared_ptr<LexiconEntryInterp>>& p_entries, QSet<M1Env::ItemID>& p_ids) const;
};

/**
 * @brief Interp of the tables
 *
 * Owns its rows (TEI_RowInterp). Shown in the tree with its heading; HTML: a table.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXTAB` (TEXT_TABLE_SIID), full vertex
 *
 * @par TEI XML tag
 * `<table>`, with `@rows` and `@cols` from the fields `TETBR` and `TETBC`. No GUID
 */
class TEI_TableInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_TableInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_TableInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_TableInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "table";}
    virtual bool teiIsStructural() const {return true;}
    virtual QString teiAttributes() const;
};

/**
 * @brief Interp of the table rows
 *
 * Owns its cells (TEI_CellInterp). HTML and editor: displayed on its own, a row is shown as a one-row table.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXTRW` (TEXT_ROW_SIID), full vertex
 *
 * @par TEI XML tag
 * `<row>`, with `@role` from the `TERRL` field. Has a GUID
 */
class TEI_RowInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_RowInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_RowInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_RowInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "row";}
    virtual bool teiIsStructural() const {return true;}
    virtual QString teiAttributes() const;
};

/**
 * @brief Interp of the table cells
 *
 * The text is in the chunks it owns (TEI_ChunkInterp). HTML: a bordered table cell.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXTCL` (TEXT_CELL_SIID), full vertex
 *
 * @par TEI XML tag
 * `<cell>`. No GUID
 */
class TEI_CellInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_CellInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_CellInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_CellInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "cell";}
};

/**
 * @brief Interp of the figures: an image and its caption
 *
 * The path of the image is in the `TEGRP` field, the caption is made of the descendants of the node. HTML: the centered image,
 * followed by the caption.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXFIG` (TEXT_FIGURE_SIID), full vertex
 *
 * @par TEI XML tag
 * `<figure>` and its `<graphic>`, both represented by this node: the GUID goes to `<figure>`, the other attributes to
 * `<graphic>`
 */
class TEI_FigureInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_FigureInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_FigureInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_FigureInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "figure";}
    virtual bool teiIsStructural() const {return true;}
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
};

/**
 * @brief Interp of the block quotations
 *
 * HTML: an indented paragraph in italics; in a `<cit>`, without space below it, since its source follows (baseTextStyled()).
 *
 * @par Associated type (gen_graph_init.py)
 * `TXQTE` (TEXT_QUOTE_SIID), full vertex
 *
 * @par TEI XML tag
 * `<quote>` in block position (in a `<div>`, the `<body>` or a `<cit>`). Has a GUID. The importer turns inline `<quote>`
 * elements into `<q>` chunks (TEI_ChunkInterp)
 */
class TEI_QuoteInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_QuoteInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_QuoteInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_QuoteInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
    QString baseTextStyled(const QString& p_extra_style);
protected:
    virtual QString teiTag() const {return "quote";}
};

/**
 * @brief Interp of the preformatted blocks
 *
 * HTML: like a block quotation (TEI_QuoteInterp), but upright, in a fixed-width font and with its line breaks kept.
 *
 * @par Associated type (gen_graph_init.py)
 * `TEIEG` (TEXT_EG_SIID), full vertex
 *
 * @par TEI XML tag
 * `<eg xml:space="preserve">`. No GUID
 */
class TEI_EgInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_EgInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_EgInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_EgInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "eg";}
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
};

/**
 * @brief Interp of the lists
 *
 * Owns its items (TEI_ItemInterp). HTML: a bulleted list, whatever its type.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXLST` (TEXT_LIST_SIID), full vertex
 *
 * @par TEI XML tag
 * `<list>` of the text, with `@type` from the `TELTP` field. No GUID. The `<list>` elements of the header are not nodes
 * of this type: they define lexicon entries (see LexiconEntryInterp)
 */
class TEI_ListInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_ListInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_ListInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_ListInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "list";}
    virtual bool teiIsStructural() const {return true;}
    virtual QString teiAttributes() const;
};

/**
 * @brief Interp of the list items
 *
 * Holds chunks (TEI_ChunkInterp) and possibly paragraphs or nested lists. HTML: a list item.
 *
 * @par Associated type (gen_graph_init.py)
 * `TXITM` (TEXT_ITEM_SIID), full vertex
 *
 * @par TEI XML tag
 * `<item>` of the lists of the text. Has a GUID
 */
class TEI_ItemInterp : public TEI_Container{
    Q_OBJECT
public:
    static TEI_ItemInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    TEI_ItemInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "TEI_ItemInterp";}
    virtual void buildTextDoc(TEI_DocBuilder& p_builder);
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString baseText();
protected:
    virtual QString teiTag() const {return "item";}
};
} // namespace M1MidPlane
#endif // INTERP_H
