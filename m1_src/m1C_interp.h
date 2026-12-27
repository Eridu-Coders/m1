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

class TreeRow : public QWidget{
    Q_OBJECT
    // friend class InterpStaticConstructor;
private:
    static QIcon cm_open;
    static QIcon cm_closed;
    // static QList<M1Store::Item_lv2*> cm_gratt;
    static std::vector<TreeRow*> cm_row_list;
    const int HOLD_DELAY = 800;

    int m_depth;
    int m_target_height;
    int m_target_baseline;
    int m_target_padding;
    int m_icon_size;
    int m_oc_x;

    M1UI::TreeDisplay* m_td_parent = nullptr;;

    bool m_drag_top = false;
    bool m_drag_bottom = false;
    bool m_block_emit = false;

    // to avoid issuing spurious debug messages upon delete after debug system has been closed
    bool m_freeze_debug = false;

    QTimer m_hold_timer;

    M1Store::Item_lv2* m_edge;
    std::shared_ptr<M1MidPlane::Interp> m_target;

    QString m_html_cache;

    void paintOpenClose(QPainter& p);
    void initiateDrag();
    void invalidateCache();
    // static InterpStaticConstructor cm_the_init;
public:
    static void init();
    static TreeRow* getTreeRow(M1Store::Item_lv2* p_edge, M1UI::TreeDisplay* p_parent, int p_depth);
    static void invalidateAllCaches();
    static void clear_row_list(){cm_row_list.clear();}

    TreeRow(M1Store::Item_lv2* p_edge, M1UI::TreeDisplay* p_tree, int p_depth);
    virtual ~TreeRow();
    void freezeDebug(){m_freeze_debug = true;}
    M1UI::TreeDisplay* treeDisplay() const {return m_td_parent;}
    TreeRow();
    TreeRow(const TreeRow& p_to_copy);
    TreeRow& operator=(const TreeRow p_to_copy);
    TreeRow& operator=(const TreeRow& p_to_copy);
    void copyFrom(const TreeRow& p_to_copy);

    void blockFocusEvents();
    void performPostUpdate();
    void performPostEditorSave();
    /// sends this row's HTML / edit widget / focused vertex to the right-hand panels (as a click on the row does)
    void emitSignals();
    void deParentTarget();

    virtual void paintEvent(QPaintEvent* p_event);
    virtual void resizeEvent(QResizeEvent *p_event);
    virtual void mouseDoubleClickEvent(QMouseEvent *p_event);
    virtual void mousePressEvent(QMouseEvent *p_event);
    virtual void mouseReleaseEvent(QMouseEvent *p_event);
    virtual void focusOutEvent(QFocusEvent *p_event);
    virtual void focusInEvent(QFocusEvent *p_event);
    virtual void contextMenuEvent(QContextMenuEvent *p_event);

    virtual void dragEnterEvent(QDragEnterEvent *p_event);
    virtual void dragMoveEvent(QDragMoveEvent *p_event);
    virtual void dragLeaveEvent(QDragLeaveEvent *p_event);
    virtual void dropEvent(QDropEvent *p_event);

    void restore_acept_drops();
    M1Store::Item_lv2* where_to_go();
    // virtual void mouseMoveEvent(QMouseEvent *p_event);

    // void deleteProxy();
    // void invalidateProxy();
    QString dbgOneLiner() const;
public slots:
    void handleMouseHold();
signals:
    void gotoVertex(M1Store::Item_lv2* p_new_vertex, M1UI::TreeRow* p_sender);
    void emitHtml(const QString& p_html);
    void emitEdit(QWidget *p_edit_widget);
    void emitFocusedVertex(M1Store::Item_lv2* p_vertex);
};

class Drag : public QDrag{
private:
    M1UI::TreeDisplay* m_td_parent;
public:
    Drag(TreeRow* p_source, M1UI::TreeDisplay* p_td_parent) : QDrag(p_source){m_td_parent = p_td_parent;}
    virtual ~Drag();
};

} // namespace M1UI

namespace M1MidPlane{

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
    /// (file @xml:id, TEI document) pairs: the lexicon files of a work (see getTEIXML())
    using TEIFileList = QList<QPair<QString, QString>>;
private:
    static std::map<M1Env::ItemID, std::shared_ptr<Interp>> cm_interp_map;
    /// see registerContextActions()
    static std::vector<ContextActionProvider> cm_context_action_providers;

    QTextEdit* m_text_edit = nullptr;

    QString m_dbgOneLinerCache;
protected:
    M1UI::TreeRow* m_tree_row = nullptr;
    M1Store::Item_lv2* m_myself  = nullptr;
    static QString cm_html_template;

    Interp();
    Interp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "BaseInterp";}
    void invalidateCache();

    QString base_html_fragment();
    QString base_edge_html_fragment(const M1Store::Item_lv2* p_edge);

    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
    virtual QString dbgOneLinerVirtual();

    virtual QString teiDocument(QStringList& p_warnings);
    virtual TEIFileList teiLexiconFiles();
public:
    static void init();
    static void startupTasks();
    static void invalidateAllCaches();
    static std::shared_ptr<Interp> getInterp(M1Store::Item_lv2* p_myself);
    static QString dbgMapContents(bool p_html);
    static QString pageHtml(M1Store::Item_lv2* p_item);
    static void garbageCollect();
    static void clearCache();
    static void forget(M1Env::ItemID p_id);
    static void registerContextActions(ContextActionProvider p_provider);
    static void buildContextActions(QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree);

    /// context menu actions specific to this Interp (added after the generic ones, before those of registerContextActions())
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){}
    /// double click on a tree row of this Interp: true if handled here (the row then does not navigate to the vertex)
    virtual bool doubleClicked(){return false;}
    /// true: this Interp must survive clearCache() and garbageCollect() (e.g. while it awaits a network answer)
    virtual bool keepInCache(){return false;}
    virtual bool internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html);

    QString getHtml(const M1Store::Item_lv2* p_edge);
    QString debugHtml(const M1Store::Item_lv2* p_edge);

    QString getTEIXML(const bool p_with_lexicon = false, TEIFileList* p_lexicon_files = nullptr, QStringList* p_warnings = nullptr);
    virtual QString getTEIXMLVirtual(const int p_indent = 0);

    void setParent(M1UI::TreeRow* p_tree_row){m_tree_row = p_tree_row;}
    bool isEmpty(){return m_myself == nullptr;}

    virtual QWidget *get_edit_widget();
    virtual bool displayOpenClose(){ return true; }
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QIcon* edgeIcon(const M1Store::Item_lv2* p_edge);
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge);
    virtual void createDescendant(M1Store::SpecialItem* p_new_edge_type, M1Store::SpecialItem* p_new_vertex_type, M1Store::InsertionPoint p_where);
    virtual M1Store::Item_lv2* where_to_go(const M1Store::Item_lv2* p_edge);
    virtual QString baseText(){return QString("Base: ") + m_myself->text();}
    virtual QString baseTextPlus(){return baseText();}

    QString dbgOneLiner(){
        m_dbgOneLinerCache = dbgOneLinerVirtual();
        return m_dbgOneLinerCache;
    }
    ~Interp();

    M1Store::Item_lv2* myself(){return m_myself;}
public slots:
    void save_text_edit();
};

/*
class AutoInterp : public Interp{
    Q_OBJECT
public:
    static AutoInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    AutoInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "AutoInterp";}
    // virtual QString getHtmlVirtual(const M1Store::Item_lv2* p_edge);
    // virtual void paintEvent(QPaintEvent* p_event);
    virtual bool displayOpenClose(){ return false; }
};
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
 * @brief Interp for work nodes (WORKS): label preceded by the author name(s) in brackets, like TextInterp
 */
class WorkInterp : public Interp{
    Q_OBJECT
public:
    static WorkInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    WorkInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "WorkInterp";}
    virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    QList<std::shared_ptr<TextInterp>> texts() const;
protected:
    virtual TEIFileList teiLexiconFiles();
public:
    virtual void addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree);
};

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
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    static QString otherDefinitionsTEIXML(const QString& p_defined, const QList<const M1Store::Item_lv2*>& p_owners,
                                          const QList<std::shared_ptr<TEI_Container>>& p_nodes, const int p_indent);
    QList<std::shared_ptr<LexiconEntryInterp>> lexiconEntries() const;
protected:
    virtual QString teiDocument(QStringList& p_warnings);
private:
    QString teiTextContent(const int p_indent) const;
};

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

class UrlInterp : public Interp{
    Q_OBJECT
public:
    static UrlInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    UrlInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "UrlInterp";}
    // virtual QString inTreeDisplayText(const M1Store::Item_lv2* p_edge);
    virtual QString getHtmlVirtual();
};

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
 */
struct PhoneCountryCode{
    QString m_code;     ///< dialing code, e.g. "+33" (value stored in PHNCC fields)
    QString m_label;    ///< country name(s) sharing that code, e.g. "France" or "Kazakhstan, Russia"
};

/**
 * @brief Interp for Contact ID nodes (CTCID) - e-mail, phone numbers, Discord IDs and social media URLs
 *
 * URL subtypes are also typed URLNK and behave like UrlInterp (displayed in the browser panel)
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
 * @brief Base of the Interps for nodes owning Contact IDs (CTCID): persons and organizations. Contact ID part of their edit
 * form and of their HTML. The Contact IDs are never exported as TEI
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
 * @brief Interp for Person nodes (PERSN) with name fields (PERHN, PERFN, PERMN, PERPN, PERNN, PERLN, PERTB, PERTL),
 * birth/death dates (PERBN, PERDN) and owned Contact IDs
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
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    QString personTEIXML(const QString& p_key, const QString& p_type, const int p_indent) const;
public slots:
    void save_person();
    void toggle_mode(bool p_full);
};

/**
 * @brief Interp for organizations (ORGN_), as described by a TEI <org>: name = label of the node, key (NMTMK), type (TETYP),
 * role (ORGRL), description (ORGDS), foundation / dissolution dates (ORGFD, ORGDD), location (ORGLC), identifier (ORGID),
 * note (ORGNT), and owned Contact IDs
 *
 * - sub-organizations: ORGN_ nodes owned (OWNS) by the organization, at any depth
 * - alternate names: ORGN_ nodes without key, linked by EQV_1 (as for persons): label = the name, TETYP = @type, TELNG = @xml:lang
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
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    QString orgTEIXML(const QHash<M1Env::ItemID, QString>& p_keys, const int p_indent, QSet<M1Env::ItemID>& p_visited) const;
public slots:
    void save_org();
};

/**
 * @brief Interp for lexicon entries (LEXEY): dictionary-like display (headword, category, language, numbered senses) and
 * edit form (label, senses (LXSNS) text; senses can be added at the bottom of the list or deleted, with renumbering)
 */
/**
 * @brief Interp for lexicon folders (LEXFL): category label + [folder label] + (entry count) in the tree,
 * table of the entries in key order in the HTML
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

    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    QString entryTEIXML(const int p_n, const QString* p_source = nullptr) const;
    QStringList senseSources() const;
    QString category() const;
    QString lemma() const;
    M1Store::Item_lv2* ownedOfType(const M1Env::SpecialItemID p_type) const;
    static QString headerListsTEIXML(const QList<std::shared_ptr<LexiconEntryInterp>>& p_entries, const int p_indent);
public slots:
    void save_entry();
    void add_sense();
    void delete_sense(M1Store::Item_lv2* p_edge);
};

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
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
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
 * @brief The TEI_DivInterp class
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
 * @brief The TEI_ParagraphInterp class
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
 * @brief The TEI_ChunkInterp class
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
public:
    virtual bool teiIsBlock() const {return false;}
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
    virtual void collectLexiconEntries(QList<std::shared_ptr<LexiconEntryInterp>>& p_entries, QSet<M1Env::ItemID>& p_ids) const;
};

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
public:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
};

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

/// <eg xml:space="preserve">: preformatted block, displayed like a paragraph-level <quote> but upright, line breaks kept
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
public:
    virtual QString getTEIXMLVirtual(const int p_indent = 0);
};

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
