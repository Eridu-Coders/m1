#ifndef M1C_TEI_INTERFACE_H
#define M1C_TEI_INTERFACE_H

#include <stack>
#include <functional>

#include <QString>
#include <QXmlStreamReader>
#include <QSet>
#include <QHash>

#include "m1B_lv2_item.h"

namespace M1Store{
class JsonInterface;
}

namespace M1MidPlane{

enum class OrgOrPerson{
    Organization = 1,
    Person
};

enum class ReturnEntityOrRole{
    Entity = 1,
    RoleFolder
};

enum class TEIEntityType{
    Div = 1,
    Paragraph,
    ChunkName,
    ChunkHi,
    ChunkTerm,
    ChunkTitle,
    ChunkQ,
    ChunkCit,
    ChunkBibl,
    ChunkHeading,
    ChunkNote,
    ChunkStanza,
    ChunkVerse,
    Table
};

// list of secondary authors
/**
 * @brief one <persName> of a <person> in the header <listPerson>: name parts by Person field (PERFN, PERLN, ...)
 */
struct PersNameTEI{
    QList<std::pair<M1Env::SpecialItemID, QString>> m_fields; ///< field --> value (parts of the same kind already joined)
    QString m_type;                                           ///< @type (birth, regnal, alias, ...)
    QString m_lang;                                           ///< @xml:lang
};

/**
 * @brief one <person> of the header <listPerson>
 */
struct PersonTEI{
    QList<PersNameTEI> m_names; ///< first = main name, others = alternate names (EQV_1/EQV_2 linked Person nodes)
    QString m_type;             ///< @type (scholar, ruler, prophet, ...) --> lexicon folder (see TEIInterface::cm_header_category)
    QString m_birth;
    QString m_death;
};

/**
 * @brief one <orgName> of an <org>
 */
struct OrgNameTEI{
    QString m_name;
    QString m_type;             ///< @type
    QString m_lang;             ///< @xml:lang
};

/**
 * @brief one <org> of the header <listOrg>, with its sub-organizations (see OrgInterp for the fields of the ORGN_ nodes)
 */
struct OrgTEI{
    QString m_key;                                                ///< @xml:id
    QList<OrgNameTEI> m_names;                                    ///< first = main name, others = alternate names
    QList<std::pair<M1Env::SpecialItemID, QString>> m_fields;     ///< field --> value (non-empty ones only)
    QList<OrgTEI> m_sub_orgs;                                     ///< nested <org>s
};

class AuthorTEI{
private:
    QString m_name;
    QString m_role;
public:
    AuthorTEI(const QString& p_name, const QString& p_role){set(p_name, p_role);}
    AuthorTEI(){}

    void set(const QString& p_name, const QString& p_role){m_name = p_name; m_role = p_role;}
    const QString& name() const {return m_name;}
    const QString& role() const {return m_role;}
    const bool isEmpty() const {return m_name.length() == 0;}
};

// Lexicon form Data
class FormLexicon{
private:
    QString m_orth;
    QString m_grammar;
public:
    FormLexicon(const QString& p_orth, const QString& p_grammar){m_orth = p_orth; m_grammar = p_grammar;}

    const QString& form() const {return m_orth;}
    const QString& grammar() const {return m_grammar;}
};

// Data for WfW
class Form_WfW{
private:
    QString m_form;
    QString m_lemma;
    QString m_pos;
    QString m_ref;
    QString m_grammar;
public:
    Form_WfW(const QString& p_form,
             const QString& p_lemma,
             const QString& p_pos,
             const QString& p_ref,
             const QString& p_grammar){
        m_form = p_form;
        m_lemma = p_lemma;
        m_pos = p_pos;
        m_ref = p_ref;
        m_grammar = p_grammar;
    }

    const QString& form() const {return m_form;}
    const QString& lemma() const {return m_lemma;}
    const QString& pos() const {return m_pos;}
    const QString& ref() const {return m_ref;}
    const QString& grammar() const {return m_grammar;}

    const QString dbgOneLiner() const {return QString("%1 [%2 %3 %5] %4").arg(m_form).arg(m_lemma).arg(m_pos).arg(m_ref).arg(m_grammar);}
};

class TEIStackLevel{
private:
    TEIEntityType m_type;
    M1Store::Item_lv2* m_item;
    // last chunk created directly under this container so far, used to know
    // whether the next chunk is the container's first child (--> no leading
    // space) and, for punctuation glued to a following Characters run, which
    // chunk the PCTRT field must be attached to. nullptr until the first child.
    M1Store::Item_lv2* m_last_child = nullptr;
    // plain text of all the Characters runs found inside this element (including
    // inside its sub-elements, when these propagate it upwards on closing). Used to
    // build the label of containers whose text is only known once they are closed
    // (<name>, <term>, <title>)
    QString m_joined_text;
    // true when the source has whitespace between the end of the last child created in this
    // container and the point currently reached --> the next chunk gets a leading space (PCTLF)
    bool m_space_pending = false;
    // opening bracket/quote(s) ending the last Characters run, glued to what follows (e.g. "see (<bibl>"):
    // becomes part of the PCTLF of the next inline element chunk instead of a chunk of its own (see
    // loadTeiInternal()). Flushed back as a Characters chunk if no such chunk follows
    QString m_pending_opener;
    // lexicon entry (LEXEY) of a <name>/<term> element (nullptr if none): its label may need the joined text on closing
    M1Store::Item_lv2* m_lex_entry = nullptr;
    // <term> without key: its key is generated from its text on closing (see generatedTermKey()), with this @xml:lang
    bool m_generate_key = false;
    QString m_generate_key_lang;
public:
    bool generateKey() const {return m_generate_key;}
    const QString& generateKeyLang() const {return m_generate_key_lang;}
    void setGenerateKey(const QString& p_lang){m_generate_key = true; m_generate_key_lang = p_lang;}
    M1Store::Item_lv2* lexEntry() const {return m_lex_entry;}
    void setLexEntry(M1Store::Item_lv2* p_entry){m_lex_entry = p_entry;}
    const QString& pendingOpener() const {return m_pending_opener;}
    void setPendingOpener(const QString& p_opener){m_pending_opener = p_opener;}
    bool spacePending() const {return m_space_pending;}
    void setSpacePending(bool p_pending){m_space_pending = p_pending;}
    TEIStackLevel(TEIEntityType p_type, M1Store::Item_lv2* p_item){m_type = p_type; m_item = p_item;}
    TEIEntityType type(){return m_type;}
    M1Store::Item_lv2* item(){return m_item;}
    M1Store::Item_lv2* lastChild(){return m_last_child;}
    void setLastChild(M1Store::Item_lv2* p_child){m_last_child = p_child;}
    const QString& joinedText() const {return m_joined_text;}
    // pieces are separated by a single space, except when the new piece begins with
    // punctuation that is glued to what precedes it (". , ; : ! ? ) ] }" etc.)
    void appendText(const QString& p_text){
        static const QString l_glued_punct = QStringLiteral(".,;:!?)]}»›’”");
        if(p_text.isEmpty()) return;
        if(!m_joined_text.isEmpty() && !l_glued_punct.contains(p_text.at(0))) m_joined_text += " ";
        m_joined_text += p_text;
    }
};

class TEIInterface{
    friend class M1Store::JsonInterface;
private:
    // class members for loadTeiInternal() only
    static std::stack<TEIStackLevel> cm_tei_elements_stack;
    /// last node created by one of the create_xxx() element functions below (lets loadTeiInternal() attach
    /// @xml:id / @ref to the node created for the current start tag, whatever the tag)
    static M1Store::Item_lv2* cm_last_created;
    /// Person nodes by NMTMK key (see getPersonFromKey()) + whether it has been filled from the existing Person nodes
    static QMap<QString, M1Store::Item_lv2*> cm_person_by_key;
    static bool cm_person_cache_loaded;
    /// <person> elements of the header <listPerson>, by @xml:id
    static QMap<QString, PersonTEI> cm_list_person;
    /// keys of the Person nodes already created or merged with <listPerson> data during the current import
    static QSet<QString> cm_person_done;
    /// top <org> elements of the header <listOrg>s, and index in it of the one holding each key (its own or that of a nested <org>)
    static QList<OrgTEI> cm_list_org;
    static QMap<QString, int> cm_org_index;
    /// indexes (in cm_list_org) of the organizations already created or merged during the current import
    static QSet<int> cm_org_done;
    /// keys whose lexicon entry already got its organization (and label) during the current import
    static QSet<QString> cm_org_entry_done;
    /// ORGN_ nodes by NMTMK key + whether it has been filled from the existing nodes (see loadOrgCache())
    static QMap<QString, M1Store::Item_lv2*> cm_org_by_key;
    static bool cm_org_cache_loaded;
    /// authors (name, key) of the current text whose Person may be created by its body: linked at the end of the import
    static QList<std::pair<QString, QString>> cm_pending_text_authors;
    /// lexicon category of each key defined in the header lists of the current file ("term", "place", "deity", ...,
    /// see lexiconCategories()), filled by preScan()
    static QMap<QString, QString> cm_header_category;
    /// work node of the current text (from the header <monogr>)
    static M1Store::Item_lv2* cm_work;
    /// lexicon folders (LEXFL) of the current work, by category
    static QMap<QString, M1Store::Item_lv2*> cm_lex_folders;
    /// lexicon entries (LEXEY) of the current work, by key (NMTMK)
    static QMap<QString, M1Store::Item_lv2*> cm_lex_entries;
    /// set by preScan(): the <body> holds only <div type="lexicon"> / <div type="bibliography"> (no text node created)
    static bool cm_lexicon_only;
    /// append mode of loadTeiInternal() (see appendToText()): existing text receiving the body, nullptr otherwise
    static M1Store::Item_lv2* cm_append_root;
    /// append mode: existing lexicon entries (of any work) that <name>/<term> keys may refer to, by key (see appendToText())
    static QMap<QString, M1Store::Item_lv2*> cm_append_entries;
    /// keys of the <monogr>/<author>s of a work created by the current import whose Person did not exist yet: linked at
    /// the end of the import, if the body created it (see linkTextToWork())
    static QStringList cm_pending_work_authors;
    /// errors found by the last preScan() (see errors())
    static QStringList cm_errors;
    /// Person name fields in canonical order (see readListPersName())
    static const QList<M1Env::SpecialItemID>& persNameFields();
    static int cm_cur_paragraph_number;

    // class members for both loadTeiInternal() and loadTeiInternal1()
    static M1Store::Item_lv2* cm_text_root;
    static QString cm_indent;
    static std::map<QString, M1Store::Item_lv2*> cm_cache_tei_ent;
    static QList<AuthorTEI> cm_author_list;

    // class members used only by loadTeiInternal1()
    static M1Store::Item_lv2* cm_lexicon_root;
    static M1Store::Item_lv2* cm_cur_chapter_vertex;
    static M1Store::Item_lv2* cm_cur_sloka_vertex;
    static int cm_cur_chapter_number;
    static int cm_cur_sloka_number;
    static QMap<QString, M1Store::Item_lv2*> cm_form_map;
    static QXmlStreamReader::TokenType cm_tt;
    static bool cm_no_read;

    static void loadTeiInternal(const QString& p_file_path, bool p_validate_only=false);
    static int completeGuids(QString& p_xml, QString& p_error);
    static QString setNameTermKey(M1Store::Item_lv2* p_chunk, const QString& p_xml_id, const QString& p_ref);
    static void readListPerson(QXmlStreamReader& p_reader);
    static PersNameTEI readListPersName(QXmlStreamReader& p_reader);
    static QString readPersonDate(QXmlStreamReader& p_reader);
    static void setPersNameFields(M1Store::Item_lv2* p_person, const PersNameTEI& p_name);
    static QString altPersNameLabel(const PersNameTEI& p_name);
    static QString persNameSignature(const QString& p_label, const QList<std::pair<M1Env::SpecialItemID, QString>>& p_fields);
    static void addAltPersName(M1Store::Item_lv2* p_person, const PersNameTEI& p_name);
    static void mergePerson(M1Store::Item_lv2* p_person, const PersonTEI& p_data);
    static void loadPersonCache();
    static M1Store::Item_lv2* getPersonFromKey(const QString& p_key);
    static M1Store::Item_lv2* getPersonForAuthor(const QString& p_key);
    static OrgTEI readOrg(QXmlStreamReader& p_reader);
    static void readListOrg(QXmlStreamReader& p_reader);
    static void registerOrgKeys(const OrgTEI& p_org, const int p_index);
    static void clearOrgData();
    static void loadOrgCache();
    static M1Store::Item_lv2* orgNode(const OrgTEI& p_org, M1Store::Item_lv2* p_parent);
    static M1Store::Item_lv2* getOrgFromKey(const QString& p_key);
    static bool linkTextAuthor(M1Store::Item_lv2* p_text, const QString& p_name, const QString& p_key, const bool p_last_chance);
    static void readMonogr(QXmlStreamReader& p_reader, QString& p_title, QString& p_subtitle, QString& p_key,
                           QList<std::pair<QString, QString>>& p_authors, QStringList* p_errors = nullptr);
    static M1Store::Item_lv2* findWork(const QString& p_title, const QString& p_key);
    static M1Store::Item_lv2* linkTextToWork(M1Store::Item_lv2* p_text, const QString& p_title, const QString& p_subtitle, const QString& p_key,
                                             const QList<std::pair<QString, QString>>& p_authors);
    // lexicon (per-work LEXFL folders / LEXEY entries, see m1C_tei_ancillaries.cpp)
    static const QStringList& lexiconCategories();
    static QString lexiconFolderLabel(const QString& p_category);
    static QString lexiconLabelPrefix(const QString& p_category);
    static QString nameTermKey(const QString& p_xml_id, const QString& p_ref);
    static void readHeaderList(QXmlStreamReader& p_reader, const QString& p_list_tag, const QString& p_category);
    static QString preScan(const QString& p_file_path);
    static void loadLexicon(M1Store::Item_lv2* p_work, bool p_create_folders);
    static bool ownsNodeOfType(const M1Store::Item_lv2* p_entry, const M1Env::SpecialItemID p_type);
    static bool isPersonEntry(const M1Store::Item_lv2* p_entry);
    static bool isOrgEntry(const M1Store::Item_lv2* p_entry);
    static M1Store::Item_lv2* lexiconOccurrence(M1Store::Item_lv2* p_chunk, const QString& p_key, const QString& p_lang,
                                                const QString& p_default_category = QString());
    static QString generatedTermKey(const QString& p_text);
    static QHash<qint64, int> quoteMarkRuns(const QString& p_file_path);
    static void updateLexiconLabel(M1Store::Item_lv2* p_entry, const QString& p_text);
    static const QString& lexiconRootLabel();
    static void loadLexiconDiv(QXmlStreamReader& p_reader, const QString& p_source_xml_id);
    static void loadTeiInternal1(const QString& p_file_path, bool p_validate_only=false);
    // static void loadTeiInternal2(const QString& p_file_path, bool p_validate_only=false);
    // static void loadTeiInternal3(const QString& p_file_path, bool p_validate_only=false);

    static M1Store::Item_lv2* getPersonOrg(
        const QString& p_name,
        const QString& p_role=QString(),
        OrgOrPerson p_is_person=OrgOrPerson::Person,
        ReturnEntityOrRole p_return=ReturnEntityOrRole::Entity);
    static QString skipUntil(int p_indent_count, QString& p_indent, QXmlStreamReader& p_xml_reader, const QString& p_elem_close);
    static AuthorTEI readPersName(QXmlStreamReader& p_xml_reader);
    static void create_text(
        const QString& p_title,
        const QString& p_alt_title,
        const QString& p_sub_title,
        const QString& p_author_text,
        const bool p_with_lexicon = false,
        M1Store::Item_lv2** p_text_root = nullptr,
        M1Store::Item_lv2** p_lexicon_root = nullptr
    );
    static void addTranslationBhashya(
        const QString& p_translation_text,
        const QString& p_language,
        const QString& p_source,
        const AuthorTEI& p_main_author,
        const AuthorTEI& p_secondary_author,
        bool p_is_translation,
        bool p_sep_above);
    static M1Store::Item_lv2* create_Lemma(const QString& p_lemma_text, const QString& p_pos_text, const QString& p_url_dict_list, M1Store::Item_lv2** p_lexicon_root = nullptr);
    static void create_Lexicon_Entry(const QString& p_lemma_text, const QString& p_pos_text, const QString& p_url_dict_list, QList<FormLexicon>& p_form_list);
    static void create_wfw_unit(
        const QString& p_sk_segment,
        const QString& p_transliteration,
        const QString& p_translation,
        QList<Form_WfW>& p_form_list,
        bool p_sep_above);
    static M1Store::Item_lv2* create_div(
        const QString& p_type,
        const QString& p_div_n,
        const QString& p_xml_id=QString());
    static M1Store::Item_lv2* create_paragraph_quote(const bool p_is_quote=false);
    static M1Store::Item_lv2* create_chunk(
        const QString& p_text,
        const QString& p_tag,
        const QString& p_type=QString(),
        const QString& p_attr_n=QString(),
        const QString& p_note_place=QString(),
        const QString& p_hi_rend=QString(),
        const QString& p_xml_id=QString(),
        const QString& p_xml_lang=QString()
    );
    static M1Store::Item_lv2* create_table(
        const int p_rows,
        const int p_columns,
        const QString& p_xml_id=QString());
    static M1Store::Item_lv2* create_table_row(const QString &l_role);
    static M1Store::Item_lv2* create_table_cell();
    static M1Store::Item_lv2* create_figure(const QString& p_picture_path);
    static M1Store::Item_lv2* create_list(const QString& p_list_type);
    static M1Store::Item_lv2* create_item();

    static QString format_tt_token(const QXmlStreamReader& p_xml_reader);
    /// non-blocking problems found by the last loadTeiGeneric() (see warnings())
    static QStringList cm_warnings;
    /// optional progress report of loadTeiGeneric(): fraction [0, 1] of the current file already read
    static std::function<void(double)> cm_progress_callback;
public:
    static void init();
    static void loadTei1(const QString& p_file_path);
    static void loadTeiGeneric(const QString& p_file_path);
    static void appendToText(const QString& p_file_path, M1Store::Item_lv2* p_text_root,
                             const QMap<QString, M1Store::Item_lv2*>& p_known_entries = QMap<QString, M1Store::Item_lv2*>());
    /// errors of the last import (preScan()) that failed (empty if none)
    static const QStringList& errors(){return cm_errors;}
    /// warnings of the last loadTeiGeneric() call (also printed on stdout)
    static const QStringList& warnings(){return cm_warnings;}
    /// work of the last loadTeiGeneric() call (nullptr if none)
    static M1Store::Item_lv2* lastWork(){return cm_work;}
    /// progress report during loadTeiGeneric() (empty function --> none)
    static void setProgressCallback(std::function<void(double)> p_callback){cm_progress_callback = p_callback;}
    /// creates the lexicon folders of a work (grouping "Lexicon" FOLDR + one LEXFL per category), as the TEI importer does
    static void createLexiconFolders(M1Store::Item_lv2* p_work){loadLexicon(p_work, true);}

    /// an existing lexicon entry of a work (see lexiconKeys())
    struct LexiconKey{
        QString m_key;              ///< NMTMK
        QString m_category;         ///< "term", "place", "deity", ... (see lexiconCategories())
        QString m_label;            ///< entry label ("[name/place] Babylon")
    };
    static const QStringList& lexiconCategoryList(){return lexiconCategories();}
    /// front/back matter and title page containers: imported as <div>s (TEXT_DIV) whose TETAG field holds the tag
    static const QSet<QString>& divLikeTags(){
        static const QSet<QString> ls_tags{"front", "back", "titlePage", "docTitle", "epigraph"};
        return ls_tags;
    }
    /// title page lines: block-level chunks (like <head>), holding inline sub-chunks
    static const QSet<QString>& titlePageTags(){
        static const QSet<QString> ls_tags{"titlePart", "byline", "docAuthor", "docDate", "docEdition", "docImprint"};
        return ls_tags;
    }
    // GUIDs and composite keys (see m1C_tei_ids.cpp)
    /// tags whose elements have a GUID (@xml:id = "_" + GUID, TEIID field), front/back matter containers included
    static bool isGuidTag(const QString& p_tag){
        static const QSet<QString> ls_tags{"div", "p", "head", "quote", "q", "figure", "row", "item"};
        return ls_tags.contains(p_tag) || divLikeTags().contains(p_tag);
    }
    static QString guidTagOf(const M1Store::Item_lv2* p_node);
    static QString guidFromXmlId(const QString& p_xml_id);
    static QString contentGuid(const QString& p_text_key, const QString& p_tag, const QString& p_content, const int p_occurrence = 1);
    static void setNewGuid(M1Store::Item_lv2* p_node);
    static bool isCompositeKey(const QString& p_key);
    static QString bareKey(const QString& p_key);
    static QString compositeTextKey(const QString& p_bare_key);
    static QString compositeWorkKey(const QString& p_bare_key);
    static void setNewTextKey(M1Store::Item_lv2* p_text);
    static void setNewWorkKey(M1Store::Item_lv2* p_work);
    static bool isKeyedTag(const QString& p_tag){return p_tag == "name" || p_tag == "term" || p_tag == "author";}
    static void migrateToGuids();
    // TEI files without (all) their GUIDs: completed on request before the import (see TEIActions::importTeiFiles())
    static int countMissingGuids(const QString& p_file_path);
    static bool supplyMissingGuids(const QString& p_file_path, QString& p_error);
    static QString lexiconFolderLabelOf(const QString& p_category){return lexiconFolderLabel(p_category);}
    static M1Store::Item_lv2* workOf(M1Store::Item_lv2* p_node);
    static QList<LexiconKey> lexiconKeys(M1Store::Item_lv2* p_work);
    static M1Store::Item_lv2* addLexiconOccurrence(M1Store::Item_lv2* p_work, M1Store::Item_lv2* p_chunk, const QString& p_key,
                                                   const QString& p_category, const QString& p_lang, const QString& p_text,
                                                   M1Store::Item_lv2* p_entity = nullptr);
    /// lexicon categories whose entries own a Person node when created from the editor (see addLexiconOccurrence())
    static bool isPersonCategory(const QString& p_category){
        return p_category == "ruler" || p_category == "scholar" || p_category == "prophet";
    }
    static M1Store::Item_lv2* existingPerson(const QString& p_key);
    /// lexicon category whose entries own an organization node (ORGN_) and are defined in a <listOrg>
    static const QString& orgCategory(){
        static const QString ls_category("people");
        return ls_category;
    }
    static M1Store::Item_lv2* existingOrg(const QString& p_key);
    static bool parseOrgTei(const QString& p_key, const QString& p_org_xml, OrgTEI& p_org, QString& p_error);
    static M1Store::Item_lv2* createOrg(const QString& p_key, const OrgTEI& p_org);
    static void attachOrg(M1Store::Item_lv2* p_entry, M1Store::Item_lv2* p_org);
    /// editor: label of a lexicon entry after one of its occurrences changed (see updateLexiconLabel(): only if the text is longer, never for persons)
    static void updateEntryLabel(M1Store::Item_lv2* p_entry, const QString& p_text){updateLexiconLabel(p_entry, p_text);}
    static bool parsePersonTei(const QString& p_key, const QString& p_person_xml, PersonTEI& p_person, QString& p_error);
    static M1Store::Item_lv2* createPerson(const QString& p_key, const PersonTEI& p_person);
    // static void loadTei2(const QString& p_file_path);
    // static void loadTei3(const QString& p_file_path);
};

} // end of namespace M1MidPlane

#endif // M1C_TEI_INTERFACE_H
