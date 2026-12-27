#include <QXmlStreamReader>
#include <QFile>
#include <QElapsedTimer>
#include <QRegularExpression>

// #include <iostream>

#include "m1C_tei_interface.h"
#include "m1A_env.h"
#include "m1A_constants.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1C_interp.h"

/**
 * @brief M1MidPlane::TEIInterface::cm_text_root
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_text_root;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_lexicon_root;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_cur_chapter_vertex;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_cur_sloka_vertex;
std::map<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_cache_tei_ent;

int M1MidPlane::TEIInterface::cm_cur_chapter_number;
int M1MidPlane::TEIInterface::cm_cur_sloka_number;
QString M1MidPlane::TEIInterface::cm_indent;

QList<M1MidPlane::AuthorTEI> M1MidPlane::TEIInterface::cm_author_list;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_form_map;

QXmlStreamReader::TokenType M1MidPlane::TEIInterface::cm_tt;
bool M1MidPlane::TEIInterface::cm_no_read = false;

std::stack<M1MidPlane::TEIStackLevel> M1MidPlane::TEIInterface::cm_tei_elements_stack;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_last_created = nullptr;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_person_by_key;
bool M1MidPlane::TEIInterface::cm_person_cache_loaded = false;
QMap<QString, M1MidPlane::PersonTEI> M1MidPlane::TEIInterface::cm_list_person;
QSet<QString> M1MidPlane::TEIInterface::cm_person_done;
int M1MidPlane::TEIInterface::cm_cur_paragraph_number;
QMap<QString, QString> M1MidPlane::TEIInterface::cm_header_category;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_work = nullptr;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_lex_folders;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_lex_entries;
bool M1MidPlane::TEIInterface::cm_lexicon_only = false;
M1Store::Item_lv2* M1MidPlane::TEIInterface::cm_append_root = nullptr;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_append_entries;
QStringList M1MidPlane::TEIInterface::cm_pending_work_authors;
QList<std::pair<QString, QString>> M1MidPlane::TEIInterface::cm_pending_text_authors;
QList<M1MidPlane::OrgTEI> M1MidPlane::TEIInterface::cm_list_org;
QMap<QString, int> M1MidPlane::TEIInterface::cm_org_index;
QSet<int> M1MidPlane::TEIInterface::cm_org_done;
QSet<QString> M1MidPlane::TEIInterface::cm_org_entry_done;
QMap<QString, M1Store::Item_lv2*> M1MidPlane::TEIInterface::cm_org_by_key;
bool M1MidPlane::TEIInterface::cm_org_cache_loaded = false;
QStringList M1MidPlane::TEIInterface::cm_errors;
QStringList M1MidPlane::TEIInterface::cm_warnings;
std::function<void(double)> M1MidPlane::TEIInterface::cm_progress_callback;

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_list(const QString& p_list_type){
    M1Store::Item_lv2* l_new_list = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<list type=%1>").arg(p_list_type)
        );
    l_new_list->setType(M1Env::TEXT_LIST_SIID);
    if(p_list_type.length() > 0) l_new_list->setFieldEdge(QString("%1").arg(p_list_type), M1Env::TEI_LIST_TYPE_SIID);
    if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception(QString("%1 outside any <div> (directly in <text>, <body>, <front> or <back>)").arg("<list>"), 1046);
    cm_tei_elements_stack.top().item()->linkTo(l_new_list, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_list;
    return l_new_list;
}
M1Store::Item_lv2* M1MidPlane::TEIInterface::create_item(){
    M1Store::Item_lv2* l_new_item = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<item>")
        );
    l_new_item->setType(M1Env::TEXT_ITEM_SIID);
    cm_tei_elements_stack.top().item()->linkTo(l_new_item, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_item;
    return l_new_item;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_figure(const QString& p_picture_path){
    if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception("<figure> outside any <div> (directly in <text>, <body>, <front> or <back>)", 1046);
    M1Store::Item_lv2* l_new_row = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<figure>")
        );
    l_new_row->setType(M1Env::TEXT_FIGURE_SIID);
    if(p_picture_path.length() > 0) l_new_row->setFieldEdge(QString("%1").arg(p_picture_path), M1Env::TEI_GRAPHIC_SIID);
    cm_tei_elements_stack.top().item()->linkTo(l_new_row, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_row;
    return l_new_row;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_table_row(const QString &p_role){
    M1Store::Item_lv2* l_new_row = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<row role=%1>").arg(p_role)
        );
    l_new_row->setType(M1Env::TEXT_ROW_SIID);
    if(p_role.length() > 0) l_new_row->setFieldEdge(QString("%1").arg(p_role), M1Env::TEI_ROW_ROLE_SIID);
    cm_tei_elements_stack.top().item()->linkTo(l_new_row, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_row;
    return l_new_row;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_table_cell(){
    M1Store::Item_lv2* l_new_cell = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<cell>")
        );
    l_new_cell->setType(M1Env::TEXT_CELL_SIID);
    cm_tei_elements_stack.top().item()->linkTo(l_new_cell, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_cell;
    return l_new_cell;
}
M1Store::Item_lv2* M1MidPlane::TEIInterface::create_table(
    const int p_rows,
    const int p_columns,
    const QString& p_xml_id){

    M1Store::Item_lv2* l_new_table = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("<table> %1 rows by %2 columns").arg(p_rows).arg(p_columns)
        );
    l_new_table->setType(M1Env::TEXT_TABLE_SIID);
    l_new_table->setFieldEdge(QString("%1").arg(p_rows), M1Env::TEI_TABLE_ROWS_SIID);
    l_new_table->setFieldEdge(QString("%1").arg(p_columns), M1Env::TEI_TABLE_COLS_SIID);
    if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception(QString("%1 outside any <div> (directly in <text>, <body>, <front> or <back>)").arg("<table>"), 1046);
    cm_tei_elements_stack.top().item()->linkTo(l_new_table, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_table;
    return l_new_table;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_div(
    const QString& p_type,
    const QString& p_div_n,
    const QString& p_xml_id){

    M1Store::Item_lv2* l_new_div = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        QString("type=[%1] n=%2").arg(p_type).arg(p_div_n)
    );
    l_new_div->setType(M1Env::TEXT_DIV_SIID);

    if(cm_tei_elements_stack.empty())
        cm_text_root->linkTo(l_new_div, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    else
        cm_tei_elements_stack.top().item()->linkTo(l_new_div, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    if(p_type.length() > 0)l_new_div->setFieldEdge(p_type, M1Env::TEI_TYPE_ATTR_SIID);
    if(p_div_n.length() > 0)l_new_div->setFieldEdge(p_div_n, M1Env::TEI_N_ATTR_SIID);
    if(p_xml_id.length() > 0) l_new_div->setFieldEdge(p_xml_id, M1Env::TEI_XMLID_ATTR_SIID);

    cm_last_created = l_new_div;
    return l_new_div;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_paragraph_quote(const bool p_is_quote){
    M1Store::Item_lv2* l_new_paragraph = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_is_quote ? "<quote>" : QString("Paragraph %1").arg(cm_cur_paragraph_number++)
    );
    if(p_is_quote)
        l_new_paragraph->setType(M1Env::TEXT_QUOTE_SIID);
    else
        l_new_paragraph->setType(M1Env::TEXT_PARA_SIID);
    if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception(QString("%1 outside any <div> (directly in <text>, <body>, <front> or <back>)").arg(p_is_quote ? QString("<quote>") : QString("<p>")), 1046);
    cm_tei_elements_stack.top().item()->linkTo(l_new_paragraph, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    cm_last_created = l_new_paragraph;
    return l_new_paragraph;
}

M1Store::Item_lv2* M1MidPlane::TEIInterface::create_chunk(
    const QString& p_text,
    const QString& p_tag,
    const QString& p_type,
    const QString& p_attr_n,
    const QString& p_note_place,
    const QString& p_hi_rend,
    const QString& p_xml_id,
    const QString& p_xml_lang
){
    if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception(QString("%1 outside any <div> (directly in <text>, <body>, <front> or <back>)").arg(p_tag == "Characters" ? QString("text \"%1\"").arg(M1Store::StorageStatic::maxLengthChop(p_text, 40)) : QString("<%1>").arg(p_tag)), 1046);
    M1Store::Item_lv2* l_new_chunk = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_text
        );
    l_new_chunk->setType(M1Env::TEXT_CHUNK_SIID);

    l_new_chunk->setFieldEdge(p_tag, M1Env::TEI_TAG_NAME_SIID);
    if(p_type.length() > 0) l_new_chunk->setFieldEdge(p_type, M1Env::TEI_TYPE_ATTR_SIID);
    if(p_attr_n.length() > 0) l_new_chunk->setFieldEdge(p_attr_n, M1Env::TEI_N_ATTR_SIID);
    if(p_xml_id.length() > 0) l_new_chunk->setFieldEdge(p_xml_id, M1Env::TEI_XMLID_ATTR_SIID);
    if(p_hi_rend.length() > 0) l_new_chunk->setFieldEdge(p_hi_rend, M1Env::TEI_REND_ATTR_SIID);
    if(p_note_place.length() > 0) l_new_chunk->setFieldEdge(p_note_place, M1Env::TEI_PLACE_ATTR_SIID);
    if(p_xml_lang.length() > 0) l_new_chunk->setFieldEdge(p_xml_lang, M1Env::TEI_LANG_ATTR_SIID);

    // leading space: only when the source has whitespace between the previous sibling and this
    // chunk (tracked by TEIStackLevel::spacePending(), see the Characters branch of loadTeiInternal()),
    // so that e.g. "(<date>2020</date>)" or "AT&amp;T" are reproduced without spurious spaces. Never
    // for the container's first child (nothing to separate from) nor for <note>/<l>/<lg>, which are
    // always rendered as self-contained blocks (footnote popup, <br/>, indented <div>)
    bool l_is_first_child = cm_tei_elements_stack.top().lastChild() == nullptr;
    QString l_pctlf;
    if(!l_is_first_child && cm_tei_elements_stack.top().spacePending() && p_tag != "note" && p_tag != "l" && p_tag != "lg")
        l_pctlf = " ";
    // opening bracket(s)/quote(s) glued to this chunk in the source ("(<bibl>"): part of its leading separator.
    // loadTeiInternal() only leaves one pending for the inline element chunks (g_opener_taking_tags)
    l_pctlf += cm_tei_elements_stack.top().pendingOpener();
    cm_tei_elements_stack.top().setPendingOpener("");
    if(l_pctlf.length() > 0) l_new_chunk->setFieldEdge(l_pctlf, M1Env::PCTLF_SIID);
    // from now on, we are inside (or just after) this chunk: no whitespace seen yet
    cm_tei_elements_stack.top().setSpacePending(false);

    cm_tei_elements_stack.top().item()->linkTo(l_new_chunk, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    cm_tei_elements_stack.top().setLastChild(l_new_chunk);

    cm_last_created = l_new_chunk;
    return l_new_chunk;
}

/**
 * @brief M1MidPlane::TEIInterface::create_text
 *
 * Create the root node of a TEI text
 *
 * The secondary authors are not created at this stage because they will automatically be when adding the translations and Bhashyas
 *
 * @param p_title
 * @param p_alt_title
 * @param p_sub_title
 * @param p_author_text
 */
void M1MidPlane::TEIInterface::create_text(
    const QString& p_title,
    const QString& p_alt_title,
    const QString& p_sub_title,
    const QString& p_author_text,
    const bool p_with_lexicon,
    M1Store::Item_lv2** p_text_root,
    M1Store::Item_lv2** p_lexicon_root
){
    M1Store::Item_lv2** l_text_root = p_text_root;
    M1Store::Item_lv2** l_lexicon_root = p_lexicon_root;

    if(l_text_root == nullptr) l_text_root = &cm_text_root;
    if(l_lexicon_root == nullptr) l_lexicon_root = &cm_lexicon_root;

    // M1Store::Item_lv2** l_text_root = &cm_text_root;
    // M1Store::Item_lv2** l_lexicon_root = &cm_lexicon_root;

    // title(s)
    (*l_text_root) = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_title);
    (*l_text_root)->setType(M1Env::TEXT_SIID);
    if(p_alt_title.length() > 0) (*l_text_root)->setFieldEdge(p_alt_title, M1Env::TEXT_ALT_TITLE_SIID);
    if(p_sub_title.length() > 0) (*l_text_root)->setFieldEdge(p_sub_title, M1Env::TEXT_SUB_TITLE_SIID);

    // Author (main author role is just 'Author'). None if the header has no author (e.g. chapters of a work, whose author
    // is that of the work, see linkTextToWork())
    if(p_author_text.trimmed().length() > 0){
        M1Store::Item_lv2* l_author = getPersonOrg(p_author_text, "Author", OrgOrPerson::Person, ReturnEntityOrRole::Entity);
        (*l_text_root)->linkTo(l_author, M1Env::TEXT_WRITTEN_BY_SIID);
    }

    // Lexicon Root
    if(p_with_lexicon){
        (*l_lexicon_root) = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            "Lexicon");
        (*l_lexicon_root)->setType(M1Env::FOLDER_SIID);
        (*l_text_root)->linkTo((*l_lexicon_root), M1Env::OWNS_SIID);
    }
}

/**
 * @brief M1MidPlane::TEIInterface::addTranslationBhashya
 *
 * Add a translation or bhashya to the current sloka (cm_cur_sloka_vertex)
 *
 * Called by loadTeiInternal1()
 *
 * @param p_translation_text
 * @param p_language
 * @param p_source
 * @param p_main_author
 * @param p_secondary_author
 * @param p_is_translation
 * @param p_sep_above
 */
void M1MidPlane::TEIInterface::addTranslationBhashya(
    const QString& p_translation_text,
    const QString& p_language,
    const QString& p_source,
    const AuthorTEI& p_main_author,
    const AuthorTEI& p_secondary_author,
    bool p_is_translation,
    bool p_sep_above)
{
    QString l_text = p_translation_text;
    l_text = l_text.replace(g_re_space, QString(" ")).trimmed();
    if(l_text.length() > 0){
        // Text node creation
        M1Store::Item_lv2* l_new_text = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            l_text);
        if(p_is_translation) l_new_text->setType(M1Env::TEXT_SLOKA_TRANSLATION_SIID);
        else l_new_text->setType(M1Env::TEXT_SLOKA_BHASHYA_SIID);
        l_new_text->setFieldEdge(p_language, M1Store::TEXT_LANGUAGE_SIID);

        M1Store::Item_lv2* l_new_edge = cm_cur_sloka_vertex->linkTo(l_new_text, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        if(p_sep_above) l_new_edge->setFlag(M1Env::EDGE_SEPABOVE);

        // Source
        if(p_source.length() > 0){ // role for an org = data source
            M1Store::Item_lv2* l_source_folder = getPersonOrg(p_source, "Data Source", OrgOrPerson::Organization, ReturnEntityOrRole::RoleFolder);
            l_new_text->linkTo(l_source_folder, M1Env::DATA_SOURCE_FROM_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
        }

        // Author
        M1Store::Item_lv2* l_author_folder = getPersonOrg(p_main_author.name(), p_main_author.role(), OrgOrPerson::Person, ReturnEntityOrRole::RoleFolder);
        l_new_text->linkTo(l_author_folder, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);

        // Secondary Author
        if(! p_secondary_author.isEmpty()){
            M1Store::Item_lv2* l_sec_author_folder = getPersonOrg(p_secondary_author.name(), p_secondary_author.role(), OrgOrPerson::Person, ReturnEntityOrRole::RoleFolder);
            l_new_text->linkTo(l_sec_author_folder, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
        }
    }
}

/**
 * @brief M1MidPlane::TEIInterface::getPersonOrg
 *
 * returns the entity itself (Person or Org) or the appropriate role folder depending on p_role and p_return
 *
 * @param p_name Person or Org name
 * @param p_role "" --> No role
 * @param p_is_person type of the entity to be created or retrieved (PERS_TYPE_SIID or ORG_TYPE_SIID)
 * @param p_return ReturnEntityOrRole::Entity --> the entity itself (person or org); otherwise the role folder (or nullptr if none found)
 * @return see above. In all cases, an Item_lv2 pointer
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::getPersonOrg(const QString& p_name, const QString& p_role, OrgOrPerson p_is_person, ReturnEntityOrRole p_return){
    M1Store::SpecialItemID l_entity_type_siid = p_is_person == OrgOrPerson::Person ? M1Env::PERS_TYPE_SIID : M1Env::ORG_TYPE_SIID;

    M1Store::Item_lv2* l_entity_existing = cm_cache_tei_ent[p_name];
    M1Store::Item_lv2* l_role_folder = nullptr;

    if(l_entity_existing == nullptr){
        l_entity_existing = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            p_name);
        l_entity_existing->setType(l_entity_type_siid);
        cm_cache_tei_ent[p_name] = l_entity_existing;
    }
    // find role folder or create it, if appropriate
    l_role_folder = l_entity_existing->find_edge_target_string(M1Env::OWNS_SIID, p_role);

    if(l_role_folder == nullptr){
        l_role_folder = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            p_role);
        l_role_folder->setType(M1Env::ROLE_FLDR_SIID);
        l_entity_existing->linkTo(l_role_folder, M1Store::OWNS_SIID);
    }
    else
        l_role_folder = l_role_folder->getTarget_lv2();

    if(p_return == ReturnEntityOrRole::Entity)
        return l_entity_existing;
    else
        return l_role_folder;
}

/**
 * @brief M1MidPlane::TEIInterface::create_Lemma
 * @param p_lemma_text
 * @param p_pos_text
 * @param p_url_dict_list
 * @param p_lexicon_root
 * @return
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::create_Lemma(
    const QString& p_lemma_text,
    const QString& p_pos_text,
    const QString& p_url_dict_list,
    M1Store::Item_lv2** p_lexicon_root)
{
    M1Store::Item_lv2** l_lexicon_root = p_lexicon_root;
    if(l_lexicon_root == nullptr) l_lexicon_root = &cm_lexicon_root;

    M1Store::Item_lv2* l_new_lemma = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_lemma_text);
    l_new_lemma->setType(M1Env::LEMMA_SIID);
    (*l_lexicon_root)->linkTo(l_new_lemma, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    l_new_lemma->setFieldEdge(p_pos_text, M1Env::TEXT_WFW_POS_SIID);

    if(p_pos_text.length() == 5)
        l_new_lemma->setType(M1Store::StorageStatic::getSpecialItemPointer(p_pos_text.toUtf8().constData()));

    if(p_url_dict_list.length() > 0){
        M1Store::Item_lv2* l_new_url = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            p_url_dict_list);
        l_new_url->setType(M1Env::TEXT_URL_LINK_SIID);
        l_new_lemma->linkTo(l_new_url, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    }
    return l_new_lemma;
}


void M1MidPlane::TEIInterface::create_Lexicon_Entry(const QString& p_lemma_text, const QString& p_pos_text, const QString& p_url_dict_list, QList<FormLexicon>& p_form_list){
    M1Store::Item_lv2* l_new_lemma = create_Lemma(p_lemma_text, p_pos_text, p_url_dict_list);
    /*
    M1Store::Item_lv2* l_new_lemma = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_lemma_text);
    l_new_lemma->setType(M1Env::LEMMA_SIID);
    cm_lexicon_root->linkTo(l_new_lemma, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

    l_new_lemma->setFieldEdge(p_pos_text, M1Env::TEXT_WFW_POS_SIID);

    if(p_pos_text.length() == 5)
        l_new_lemma->setType(M1Store::StorageStatic::getSpecialItemPointer(p_pos_text.toUtf8().constData()));

    M1Store::Item_lv2* l_new_url = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_url_dict_list);
    l_new_url->setType(M1Env::TEXT_URL_LINK_SIID);
    l_new_lemma->linkTo(l_new_url, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    */

    // forms
    for(const auto &f: p_form_list){
        M1Store::Item_lv2* l_new_form = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            f.form());
        l_new_form->setType(M1Env::TEXT_WFW_FORM_SIID);
        l_new_lemma->linkTo(l_new_form, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        QString l_key = QString("%1-%2").arg(f.form()).arg(p_lemma_text);
        qCDebug(g_cat_tei).noquote() << QString("l_key: [%1]").arg(l_key);
        cm_form_map[l_key] = l_new_form;

        for(const QString& l_gram_alternative : f.grammar().split("|")){
            for(const QString& l_gram_code_1 : l_gram_alternative.split("-"))
                if(l_gram_code_1 == "GNFEM/GNEUT/GMASC" || l_gram_code_1 == "**no analysis**")
                    l_new_form->setFieldEdge(l_gram_code_1, M1Env::TEXT_LEXICON_GRAMMAR_SIID);
                else
                    for(const QString& l_gram_code_2 : l_gram_code_1.split("/"))
                        l_new_form->setType(M1Store::StorageStatic::getSpecialItemPointer(l_gram_code_2.toUtf8().constData()));
        }
    }
}

/**
 * @brief M1MidPlane::TEIInterface::create_wfw_unit
 *
 * \todo properly handle M1Store::InsertionPoint::none in M1Store::Item_lv2::linkTo()
 *
 * @param p_sk_segment
 * @param p_transliteration
 * @param p_translation
 * @param p_form_list
 */
void M1MidPlane::TEIInterface::create_wfw_unit(
    const QString& p_sk_segment,
    const QString& p_transliteration,
    const QString& p_translation,
    QList<Form_WfW>& p_form_list,
    bool p_sep_above)
{
    M1Store::Item_lv2* l_new_wfw_unit = M1Store::Item_lv2::getNew(
        // vertex flags
        M1Env::FULL_VERTEX,
        // label
        p_sk_segment);
    l_new_wfw_unit->setType(M1Env::TEXT_WFW_UNIT_SIID);

    M1Store::Item_lv2* l_new_edge = cm_cur_sloka_vertex->linkTo(l_new_wfw_unit, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    if(p_sep_above) l_new_edge->setFlag(M1Env::EDGE_SEPABOVE);

    l_new_wfw_unit->setFieldEdge(p_transliteration, M1Env::TEXT_WFW_TRANSLIT_SIID);
    l_new_wfw_unit->setFieldEdge(p_translation, M1Env::TEXT_WFW_TRANSLAT_SIID);

    for(const Form_WfW& f: std::as_const(p_form_list)){
        for(const auto& l_lemma : f.lemma().split("॥")){
            QString l_key = QString("%1-%2").arg(f.form()).arg(f.lemma());
            qCDebug(g_cat_tei).noquote() << QString("l_key: [%1] found: %2").arg(l_key).arg(cm_form_map.constFind(l_key) == cm_form_map.cend() ? "No" : "yes");
            M1Store::Item_lv2* l_form = cm_form_map[QString("%1-%2").arg(f.form()).arg(l_lemma)];
            M1Store::Item_lv2* l_occur_edge = cm_text_root->linkTo(l_form, M1Env::OCCUR_SIID, M1Store::InsertionPoint::special_override, M1Store::InsertionPoint::none);
            l_new_wfw_unit->linkTo(l_occur_edge, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            l_form->linkTo(l_new_wfw_unit, M1Env::OCCURS_IN_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::none);
        }
        /*
        M1Store::Item_lv2* l_new_wfw_form = M1Store::Item_lv2::getNew(
            // vertex flags
            M1Env::FULL_VERTEX,
            // label
            f.form());
        l_new_wfw_form->setType(M1Env::TEXT_WFW_FORM_SIID);
        l_new_wfw_unit->linkTo(l_new_wfw_form, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        l_new_wfw_form->setFieldEdge(f.pos(), M1Env::TEXT_WFW_POS_SIID);
        l_new_wfw_form->setFieldEdge(f.grammar(), M1Env::TEXT_WFW_GRM_SIID);
        */
    }
}

/**
 * @brief M1MidPlane::TEIInterface::skipUntil
 * @param p_indent_count
 * @param p_indent
 * @param p_xml_reader
 * @param p_elem_close
 * @return
 */
QString M1MidPlane::TEIInterface::skipUntil(int p_indent_count, QString& p_indent, QXmlStreamReader& p_xml_reader, const QString& p_elem_close){
    QString l_ret;
    qCDebug(g_cat_tei).noquote() << p_indent << QString("Skip until <%1>").arg(p_elem_close);
    p_indent += QString(" ").repeated(p_indent_count);
    while (!p_xml_reader.atEnd()) {
        QXmlStreamReader::TokenType l_tt = p_xml_reader.readNext();
        if(p_xml_reader.hasError()){
            qCDebug(g_cat_tmp_spotlight).noquote() << "TEI read, skipUntil" << QString("p_xml_reader.error(): %1 %2")
            .arg(p_xml_reader.error())
                .arg(p_xml_reader.errorString());
            qCDebug(g_cat_tmp_spotlight).noquote() << "l_ret                         :" << l_ret;
            qCDebug(g_cat_tmp_spotlight).noquote() << "cm_cur_chapter_number         :" << cm_cur_chapter_number;
            qCDebug(g_cat_tmp_spotlight).noquote() << "cm_cur_sloka_number           :" << cm_cur_sloka_number;
            qCDebug(g_cat_tmp_spotlight).noquote() << "l_tt                          :" << l_tt;
            qCDebug(g_cat_tmp_spotlight).noquote() << "p_xml_reader.name()           :" << p_xml_reader.name();
            qCDebug(g_cat_tmp_spotlight).noquote() << "p_xml_reader.lineNumber()     :" << p_xml_reader.lineNumber();
            qCDebug(g_cat_tmp_spotlight).noquote() << "p_xml_reader.columnNumber()   :" << p_xml_reader.columnNumber();
            qCDebug(g_cat_tmp_spotlight).noquote() << "p_xml_reader.characterOffset():" << p_xml_reader.characterOffset();
            qCDebug(g_cat_tmp_spotlight).noquote() << "isCDATA                        " << (p_xml_reader.isCDATA() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isCharacters                   " << (p_xml_reader.isCharacters() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isComment                      " << (p_xml_reader.isComment() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isEndDocument                  " << (p_xml_reader.isDTD() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isEndDocument                  " << (p_xml_reader.isEndDocument() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isEndElement                   " << (p_xml_reader.isEndElement() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isEntityReference              " << (p_xml_reader.isEntityReference() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isProcessingInstruction        " << (p_xml_reader.isProcessingInstruction() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isStandaloneDocument           " << (p_xml_reader.isStandaloneDocument() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isStartDocument                " << (p_xml_reader.isStartDocument() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isStartElement                 " << (p_xml_reader.isStartElement() ? "true" : "false");
            qCDebug(g_cat_tmp_spotlight).noquote() << "isWhitespace                   " << (p_xml_reader.isWhitespace() ? "true" : "false");
            std::_Exit(0);
        }

        QStringView l_tok_name = p_xml_reader.name();
        qCDebug(g_cat_tei).noquote() << p_indent << "Token Type: " << l_tt << p_xml_reader.name();

        if(l_tt == QXmlStreamReader::EndElement && l_tok_name == p_elem_close){
            p_indent.chop(p_indent_count);
            qCDebug(g_cat_tei).noquote() << p_indent << QString("End of skip until <%1>: %2").arg(p_elem_close).arg(l_ret);
            break; // from while (!p_xml_reader.atEnd())
        }
        else {
            if(l_tt == QXmlStreamReader::StartElement &&  l_tok_name != "br") l_ret += QString("<%1>").arg(l_tok_name);
            else if(l_tt == QXmlStreamReader::EndElement) l_ret += QString("</%1>").arg(l_tok_name);
            else if(l_tt == QXmlStreamReader::Characters){
                QString l_characters = p_xml_reader.text().toString().trimmed();
                l_ret += l_characters;
            }
        }
    }
    return l_ret;
}

M1MidPlane::AuthorTEI M1MidPlane::TEIInterface::readPersName(QXmlStreamReader& p_xml_reader){
    M1MidPlane::AuthorTEI l_ret;

    cm_tt = p_xml_reader.readNext();
    if(cm_tt == QXmlStreamReader::StartElement && p_xml_reader.name() == "persName"){
        QXmlStreamReader::TokenType l_tt_name = p_xml_reader.readNext();
        if(l_tt_name != QXmlStreamReader::Characters) throw M1Env::M1Exception("<persName> not followed by Characters", 1001);
        QString l_author_name = p_xml_reader.text().toString().trimmed();

        QXmlStreamReader::TokenType l_tt_role_1 = p_xml_reader.readNext();
        if(l_tt_role_1 != QXmlStreamReader::StartElement || p_xml_reader.name() != "roleName") throw M1Env::M1Exception("<roleName> not found", 1001);
        QXmlStreamReader::TokenType l_tt_role_2 = p_xml_reader.readNext();
        if(l_tt_role_2 != QXmlStreamReader::Characters) throw M1Env::M1Exception("<roleName> not followed by Characters", 1001);
        QString l_author_role = p_xml_reader.text().toString().trimmed();

        l_ret.set(l_author_name, l_author_role);

        QXmlStreamReader::TokenType l_tt_role_3 = p_xml_reader.readNext();
        if(l_tt_role_3 != QXmlStreamReader::EndElement || p_xml_reader.name() != "roleName") throw M1Env::M1Exception("</roleName> not found", 1001);
        QXmlStreamReader::TokenType l_tt_pers = p_xml_reader.readNext();
        if(l_tt_pers != QXmlStreamReader::EndElement || p_xml_reader.name() != "persName") throw M1Env::M1Exception("</persName> not found", 1001);
    }
    else cm_no_read = true;

    return l_ret;
}

QString M1MidPlane::TEIInterface::format_tt_token(const QXmlStreamReader& p_xml_reader){
    QString l_tok_name = p_xml_reader.name().toString();
    QString l_ret;

    if(p_xml_reader.tokenType() == QXmlStreamReader::StartElement){
        QXmlStreamAttributes attributes = p_xml_reader.attributes();
        QString l_attr_string;
        for (const QXmlStreamAttribute &l_attr : attributes) {
            // Reconstruct the string: name="value"
            l_attr_string += l_attr.qualifiedName().toString() +
                          "=\"" +
                          l_attr.value().toString() +
                          "\" ";
        }
        l_ret = QString("<%1>%2").arg(l_tok_name).arg(l_attr_string.length() > 0 ? " " + l_attr_string : "");
    }
    else
        l_ret = ((p_xml_reader.tokenType() == QXmlStreamReader::Characters) ?
                    "CHAR: " + M1Store::StorageStatic::maxLengthChop(p_xml_reader.text().toString().trimmed(), 50) :
                    ((p_xml_reader.tokenType() == QXmlStreamReader::EndElement) ?
                        QString("</%1>").arg(l_tok_name) :
                        "Bare Token: " + l_tok_name));

    return l_ret + QString(" [%1]").arg(p_xml_reader.tokenType());
}


/**
 * @brief Read the <listPerson> of the TEI header (reader positioned on its start tag) into cm_list_person
 *
 * Only <person> elements having an @xml:id and at least one <persName> are kept. Within a <person>, only <persName>,
 * <birth> and <death> are used (<note>, etc. are ignored). Nested lists are skipped. On return, the reader is
 * positioned on the </listPerson> end tag.
 *
 * @param p_reader the XML reader
 */
void M1MidPlane::TEIInterface::readListPerson(QXmlStreamReader& p_reader){
    while(p_reader.readNextStartElement()){
        if(p_reader.name() != QString("person")){
            p_reader.skipCurrentElement();
            continue;
        }
        QString l_key = p_reader.attributes().value("xml:id").toString().trimmed();
        PersonTEI l_person;
        l_person.m_type = p_reader.attributes().value("type").toString().trimmed();
        while(p_reader.readNextStartElement()){
            if(p_reader.name() == QString("persName")) l_person.m_names.append(readListPersName(p_reader));
            else if(p_reader.name() == QString("birth")) l_person.m_birth = readPersonDate(p_reader);
            else if(p_reader.name() == QString("death")) l_person.m_death = readPersonDate(p_reader);
            else p_reader.skipCurrentElement();
        }
        if(l_key.length() > 0 && l_person.m_names.size() > 0){
            if(cm_list_person.contains(l_key))
                qCDebug(g_cat_tei).noquote() << QString("<listPerson> duplicate <person xml:id=\"%1\"> (last one kept)").arg(l_key);
            cm_list_person[l_key] = l_person;
        }
        else
            qCDebug(g_cat_tei).noquote() << QString("<listPerson> <person> without @xml:id or <persName> ignored [%1]").arg(l_key);
    }
    qCDebug(g_cat_tei).noquote() << QString("<listPerson> %1 person(s)").arg(cm_list_person.size());
}

/**
 * @brief Read a <persName> (reader positioned on its start tag) and map its parts to Person fields
 *
 * - <roleName type="honorific"> --> PERHN, other <roleName> --> PERTL (", " separated)
 * - <forename type="first"> or first untyped <forename> --> PERFN, other <forename> --> PERMN
 * - <genName type="generational"> --> PERGN, other <genName> (regnal) --> PERRN
 * - <surname type="patronymic">, <addName type="patronymic"> --> PERPN
 * - <surname> --> PERLN
 * - <addName type="toponymic">, <placeName> --> PERTB
 * - <addName type="alias"> --> PERAL (", " separated)
 * - other <addName> (cognomen, epithet, nickname, sobriquet, ...) --> PERNN (", " separated, document order)
 * - <nameLink> is prefixed to the following part ("de" + "Sade" --> "de Sade", "d'" + "Arc" --> "d'Arc")
 *
 * The text of a part includes that of its descendants (<addName><nameLink>of</nameLink> <placeName>Babylon</placeName></addName>
 * --> "of Babylon"). On return, the reader is positioned on the </persName> end tag.
 *
 * @param p_reader the XML reader
 * @return the name fields, in the canonical field order (see PersonInterp::namesText())
 */
M1MidPlane::PersNameTEI M1MidPlane::TEIInterface::readListPersName(QXmlStreamReader& p_reader){
    PersNameTEI l_name;
    l_name.m_type = p_reader.attributes().value("type").toString().trimmed();
    l_name.m_lang = p_reader.attributes().value("xml:lang").toString().trimmed();

    QMap<M1Env::SpecialItemID, QStringList> l_parts;
    QString l_pending_link;
    while(p_reader.readNextStartElement()){
        QString l_tag = p_reader.name().toString();
        QString l_type = p_reader.attributes().value("type").toString().trimmed();
        QString l_text = p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
        if(l_text.length() == 0) continue;

        if(l_tag == "nameLink"){
            l_pending_link = l_pending_link.length() > 0 ? l_pending_link + " " + l_text : l_text;
            continue;
        }
        if(l_pending_link.length() > 0){
            l_text = (l_pending_link.endsWith('\'') || l_pending_link.endsWith(QChar(0x2019))) ? l_pending_link + l_text : l_pending_link + " " + l_text;
            l_pending_link.clear();
        }

        M1Env::SpecialItemID l_field;
        if(l_tag == "roleName") l_field = (l_type == "honorific") ? M1Env::PERS_HONORIFIC_SIID : M1Env::PERS_TITLE_SIID;
        else if(l_tag == "forename")
            l_field = (l_type == "first" || (l_type != "middle" && !l_parts.contains(M1Env::PERS_FIRST_NAME_SIID))) ?
                          M1Env::PERS_FIRST_NAME_SIID : M1Env::PERS_MIDDLE_NAME_SIID;
        else if(l_tag == "genName") l_field = (l_type == "generational") ? M1Env::PERS_GENERATIONAL_SIID : M1Env::PERS_REGNAL_SIID;
        else if(l_tag == "surname") l_field = (l_type == "patronymic") ? M1Env::PERS_PATRONYMIC_SIID : M1Env::PERS_LAST_NAME_SIID;
        else if(l_tag == "placeName") l_field = M1Env::PERS_TOPONYMIC_SIID;
        else if(l_tag == "addName"){
            if(l_type == "patronymic") l_field = M1Env::PERS_PATRONYMIC_SIID;
            else if(l_type == "toponymic") l_field = M1Env::PERS_TOPONYMIC_SIID;
            else if(l_type == "alias") l_field = M1Env::PERS_ALIAS_SIID;
            else l_field = M1Env::PERS_NICKNAME_SIID;
        }
        else{
            qCDebug(g_cat_tei).noquote() << QString("<persName> part <%1> ignored [%2]").arg(l_tag).arg(l_text);
            continue;
        }
        l_parts[l_field].append(l_text);
    }
    // trailing <nameLink> with nothing after it
    if(l_pending_link.length() > 0) l_parts[M1Env::PERS_LAST_NAME_SIID].append(l_pending_link);

    for(const M1Env::SpecialItemID l_field : persNameFields())
        if(l_parts.contains(l_field)){
            bool l_comma = (l_field == M1Env::PERS_TITLE_SIID || l_field == M1Env::PERS_NICKNAME_SIID || l_field == M1Env::PERS_ALIAS_SIID);
            l_name.m_fields.append({l_field, l_parts[l_field].join(l_comma ? ", " : " ")});
        }
    return l_name;
}

/**
 * @brief Read a <birth> or <death> element (reader positioned on its start tag)
 *
 * The element text is used if there is one ("c. 1810 BCE"), otherwise @when, or @notBefore/@notAfter ("1820 BCE/1800 BCE"),
 * or @from/@to. ISO years lose their leading zeros ("0565-11-14" --> "565-11-14") and negative years become BCE
 * ("-0685" --> "685 BCE").
 *
 * @param p_reader the XML reader
 * @return the date text ("" if none)
 */
QString M1MidPlane::TEIInterface::readPersonDate(QXmlStreamReader& p_reader){
    auto l_fmt = [](const QString& p_iso) -> QString {
        static const QRegularExpression ls_re(R"(^(-?)0*(\d+)(.*)$)");
        QRegularExpressionMatch l_m = ls_re.match(p_iso.trimmed());
        if(!l_m.hasMatch()) return p_iso.trimmed();
        if(l_m.captured(1) == "-") return QString("%1%2 BCE").arg(l_m.captured(2)).arg(l_m.captured(3));
        return l_m.captured(2) + l_m.captured(3);
    };
    QXmlStreamAttributes l_attr = p_reader.attributes();
    QString l_text = p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
    if(l_text.length() > 0) return l_text;
    if(l_attr.hasAttribute("when")) return l_fmt(l_attr.value("when").toString());
    for(const auto& l_range : {std::pair<QString, QString>{"notBefore", "notAfter"}, std::pair<QString, QString>{"from", "to"}}){
        QString l_lo = l_attr.value(l_range.first).toString();
        QString l_hi = l_attr.value(l_range.second).toString();
        if(l_lo.length() > 0 && l_hi.length() > 0) return QString("%1/%2").arg(l_fmt(l_lo)).arg(l_fmt(l_hi));
        if(l_lo.length() > 0) return QString("after %1").arg(l_fmt(l_lo));
        if(l_hi.length() > 0) return QString("before %1").arg(l_fmt(l_hi));
    }
    return "";
}

/**
 * @brief Set the name fields of a Person node from a <persName>
 */
void M1MidPlane::TEIInterface::setPersNameFields(M1Store::Item_lv2* p_person, const PersNameTEI& p_name){
    for(const auto& l_field : p_name.m_fields)
        p_person->setFieldEdge(l_field.second, l_field.first);
}

/**
 * @brief Fill cm_person_by_key from the existing Person nodes having an NMTMK key (once per loadTeiInternal() call)
 *
 * Existing Person nodes (from previous imports) are found through the ITO edges of the Person type node
 */
void M1MidPlane::TEIInterface::loadPersonCache(){
    if(cm_person_cache_loaded) return;
    cm_person_by_key.clear();
    M1Store::Item_lv2* l_person_type = M1Store::Item_lv2::getExisting(M1Env::PERS_TYPE_SIID);
    for(M1Store::Item_lv2_iterator l_it = l_person_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            M1Store::Item_lv2* l_person = l_it.at()->getTarget_lv2();
            QString l_key = l_person->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
            if(l_key.length() > 0) cm_person_by_key[l_key] = l_person;
        }
    cm_person_cache_loaded = true;
    qCDebug(g_cat_tei).noquote() << QString("Person cache loaded: %1 keyed Person node(s)").arg(cm_person_by_key.size());
}

/**
 * @brief Existing Person node for a work author (<monogr>/<author xml:id="...">)
 *
 * No Person node is ever created here: Person nodes are only created through their lexicon entry (see lexiconOccurrence())
 *
 * @param p_key @xml:id (or @ref without '#') of the <author>; if empty, no Person is returned
 * @return the Person node having this NMTMK key (nullptr if none)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::getPersonForAuthor(const QString& p_key){
    if(p_key.length() == 0) return nullptr;
    loadPersonCache();
    return cm_person_by_key.value(p_key, nullptr);
}

/**
 * @brief Read the header <monogr> (reader positioned on its start tag): the work the text belongs to
 *
 * On return, the reader is positioned on the </monogr> end tag.
 *
 * @param p_reader the XML reader
 * @param p_title [out] work title (text of the first <title>)
 * @param p_subtitle [out] work subtitle (text of the <title type="sub">, "" if none)
 * @param p_key [out] @xml:id of the <title> ("" if none)
 * @param p_authors [out] (key, text) of each <author> (key = @ref without '#')
 * @param p_errors receives the <author>s having an @xml:id: it belongs in the <listPerson> (nullptr allowed)
 */
void M1MidPlane::TEIInterface::readMonogr(QXmlStreamReader& p_reader, QString& p_title, QString& p_subtitle, QString& p_key, QList<std::pair<QString, QString>>& p_authors, QStringList* p_errors){
    while(p_reader.readNextStartElement()){
        if(p_reader.name() == QString("title") && p_title.length() == 0){
            p_key = p_reader.attributes().value("xml:id").toString().trimmed();
            p_title = p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
        }
        else if(p_reader.name() == QString("title") && p_reader.attributes().value("type") == QString("sub"))
            p_subtitle = p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
        else if(p_reader.name() == QString("author")){
            const QString l_key = nameTermKey(QString(), p_reader.attributes().value("ref").toString());
            if(p_errors != nullptr && p_reader.attributes().hasAttribute("xml:id"))
                p_errors->append(QString("line %1: header <author xml:id=\"%2\">: its key goes in @ref, its @xml:id in <listPerson>")
                                     .arg(p_reader.lineNumber()).arg(p_reader.attributes().value("xml:id").toString()));
            p_authors.append({l_key, p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified()});
        }
        else p_reader.skipCurrentElement();
    }
    qCDebug(g_cat_tei).noquote() << QString("<monogr> [%1] %2 (%3 author(s))").arg(p_key).arg(p_title).arg(p_authors.size());
}

/**
 * @brief Connect the text root to the work it belongs to (from the header <monogr>): text --Belongs to--> work
 *
 * The work (type WORKS, label = title, TEXID = @xml:id of the <title>) is looked up among the existing works (see
 * findWork()). If it does not exist, it is created and linked to its author(s) whose Person node already exists
 * (work --Written by--> Person, see getPersonForAuthor()); the others are linked at the end of the import if the body
 * created their Person (cm_pending_work_authors). An existing work is left as is.
 *
 * @param p_text the text root node
 * @param p_title work title
 * @param p_subtitle work subtitle ("" if none), used if the work is created: TXTST node owned by the work
 * @param p_key @xml:id of the <monogr>/<title>
 * @param p_authors (key, text) of the <monogr>/<author> elements
 * @return the work node (nullptr if no title)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::linkTextToWork(M1Store::Item_lv2* p_text, const QString& p_title, const QString& p_subtitle, const QString& p_key,
                                                         const QList<std::pair<QString, QString>>& p_authors){
    if(p_title.length() == 0 || p_text == nullptr) return nullptr;

    M1Store::Item_lv2* l_work = findWork(p_title, p_key);
    if(l_work == nullptr){
        l_work = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_title.toUtf8().constData());
        l_work->setType(M1Env::WORKS_SIID);
        if(p_key.length() > 0) l_work->setFieldEdge(p_key, M1Env::TEI_XMLID_ATTR_SIID);
        // same structure as TEIActions::createWork()
        if(p_subtitle.length() > 0){
            M1Store::Item_lv2* l_sub = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_subtitle);
            l_sub->setType(M1Env::SUBTITLE_SIID);
            l_work->linkTo(l_sub, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_auto, M1Store::InsertionPoint::at_top);
        }
        for(const auto& l_author : p_authors){
            M1Store::Item_lv2* l_person = getPersonForAuthor(l_author.first);
            // once an author is pending, the next ones are as well: their order is kept
            if(l_person != nullptr && cm_pending_work_authors.isEmpty())
                l_work->linkTo(l_person, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
            // Person created later by the body of this file, if at all (see the end of loadTeiInternal())
            else if(l_author.first.length() > 0) cm_pending_work_authors.append(l_author.first);
        }
        qCDebug(g_cat_tei).noquote() << QString("New work [%1] %2").arg(p_key).arg(p_title);
    }

    // chapters listed below the work in import order
    p_text->linkTo(l_work, M1Env::BLNGS_SIID, M1Store::InsertionPoint::at_top, M1Store::InsertionPoint::at_bottom);
    return l_work;
}

/**
 * @brief Existing work node (type WORKS) having this TEXID key if p_key is not empty, this label otherwise
 * @param p_title work title (<monogr>/<title> text)
 * @param p_key @xml:id of the <monogr>/<title>
 * @return the work node or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::findWork(const QString& p_title, const QString& p_key){
    M1Store::Item_lv2* l_works_type = M1Store::Item_lv2::getExisting(M1Env::WORKS_SIID);
    for(M1Store::Item_lv2_iterator l_it = l_works_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            M1Store::Item_lv2* l_candidate = l_it.at()->getTarget_lv2();
            if(p_key.length() > 0 ? l_candidate->getField(M1Env::TEI_XMLID_ATTR_SIID) == p_key : QString(l_candidate->text()) == p_title)
                return l_candidate;
        }
    return nullptr;
}

/**
 * @brief Person name fields, in canonical (display) order
 */
const QList<M1Env::SpecialItemID>& M1MidPlane::TEIInterface::persNameFields(){
    static const QList<M1Env::SpecialItemID> ls_fields{
        M1Env::PERS_HONORIFIC_SIID, M1Env::PERS_FIRST_NAME_SIID, M1Env::PERS_MIDDLE_NAME_SIID, M1Env::PERS_REGNAL_SIID,
        M1Env::PERS_PATRONYMIC_SIID, M1Env::PERS_NICKNAME_SIID, M1Env::PERS_LAST_NAME_SIID, M1Env::PERS_GENERATIONAL_SIID,
        M1Env::PERS_TOPONYMIC_SIID, M1Env::PERS_ALIAS_SIID, M1Env::PERS_TITLE_SIID};
    return ls_fields;
}

/**
 * @brief Label of an alternate-name Person node: @type (birth --> "birth name", ...) + @xml:lang in brackets ("birth name [la]")
 */
QString M1MidPlane::TEIInterface::altPersNameLabel(const PersNameTEI& p_name){
    static const QMap<QString, QString> ls_type_labels{{"birth", "birth name"}, {"regnal", "regnal name"}, {"full", "full name"}};
    QString l_label = ls_type_labels.value(p_name.m_type, p_name.m_type);
    if(p_name.m_lang.length() > 0) l_label = l_label.length() > 0 ? QString("%1 [%2]").arg(l_label).arg(p_name.m_lang) : QString("[%1]").arg(p_name.m_lang);
    return l_label;
}

/**
 * @brief Identity of an alternate name (label + name fields), used to avoid adding the same alternate name twice
 */
QString M1MidPlane::TEIInterface::persNameSignature(const QString& p_label, const QList<std::pair<M1Env::SpecialItemID, QString>>& p_fields){
    QStringList l_parts{p_label};
    for(const auto& l_field : p_fields) l_parts.append(QString("%1=%2").arg(l_field.first).arg(l_field.second));
    return l_parts.join("|");
}

/**
 * @brief Create an alternate-name Person node and link it to the main one (main --EQV_1--> alternate, EQV_2 reciprocal)
 */
void M1MidPlane::TEIInterface::addAltPersName(M1Store::Item_lv2* p_person, const PersNameTEI& p_name){
    M1Store::Item_lv2* l_alt = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, altPersNameLabel(p_name).toUtf8().constData());
    l_alt->setType(M1Env::PERS_TYPE_SIID);
    setPersNameFields(l_alt, p_name);
    l_alt->updateSearchStringFromFields();
    p_person->linkTo(l_alt, M1Env::EQUIVALENT_1_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
}

/**
 * @brief Complete an existing Person node with <listPerson> data (e.g. the same <person> in a later chapter)
 *
 * Nothing is overwritten: only empty fields (main name, birth/death dates) are filled and alternate names not yet
 * present (same label and same fields) are added.
 *
 * @param p_person the existing Person node
 * @param p_data <listPerson> data for its key
 */
void M1MidPlane::TEIInterface::mergePerson(M1Store::Item_lv2* p_person, const PersonTEI& p_data){
    int l_added = 0;
    for(const auto& l_field : p_data.m_names.first().m_fields)
        if(p_person->getField(l_field.first).length() == 0){
            p_person->setFieldEdge(l_field.second, l_field.first);
            l_added++;
        }
    for(const auto& l_date : {std::pair<M1Env::SpecialItemID, QString>{M1Env::PERS_BIRTH_DATE_SIID, p_data.m_birth},
                              std::pair<M1Env::SpecialItemID, QString>{M1Env::PERS_DEATH_DATE_SIID, p_data.m_death}})
        if(l_date.second.length() > 0 && p_person->getField(l_date.first).length() == 0){
            p_person->setFieldEdge(l_date.second, l_date.first);
            l_added++;
        }

    // existing alternate names
    QSet<QString> l_existing;
    for(M1Store::Item_lv2_iterator l_it = p_person->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::EQUIVALENT_1_SIID)){
            M1Store::Item_lv2* l_alt = l_it.at()->getTarget_lv2();
            QList<std::pair<M1Env::SpecialItemID, QString>> l_fields;
            for(const M1Env::SpecialItemID l_field : persNameFields()){
                QString l_val = l_alt->getField(l_field);
                if(l_val.length() > 0) l_fields.append({l_field, l_val});
            }
            l_existing.insert(persNameSignature(QString(l_alt->text()), l_fields));
        }
    for(int i = 1; i < p_data.m_names.size(); i++){
        const PersNameTEI& l_name = p_data.m_names.at(i);
        QString l_sig = persNameSignature(altPersNameLabel(l_name), l_name.m_fields);
        if(!l_existing.contains(l_sig)){
            addAltPersName(p_person, l_name);
            l_existing.insert(l_sig);
            l_added++;
        }
    }
    if(l_added > 0)
        qCDebug(g_cat_tei).noquote() << QString("Person [%1] completed: %2 field(s)/alternate name(s) added")
                                            .arg(p_person->getField(M1Env::TEI_NAME_TERM_KEY_SIID)).arg(l_added);
}

/**
 * @brief Get the Person node having this key in its NMTMK field, or create it from the <listPerson> data if there is none
 *
 * Only keys present in the <listPerson> of the current file are considered (nullptr otherwise).
 *
 * Existing Person nodes (from previous imports, see loadPersonCache()) are completed with the <listPerson> data of the
 * current file, without overwriting anything (see mergePerson()), once per import.
 *
 * A new Person node gets the fields of the first <persName>, the birth/death dates and the NMTMK key. Each additional
 * <persName> becomes a separate Person node (no NMTMK key, label = its @type/@xml:lang, e.g. "birth name [la]"),
 * linked to the main one by an EQV_1 edge (EQV_2 reciprocal).
 *
 * @param p_key @xml:id of a <person> in <listPerson>
 * @return the Person node or nullptr if the key is not in <listPerson>
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::getPersonFromKey(const QString& p_key){
    if(!cm_list_person.contains(p_key)) return nullptr;

    loadPersonCache();
    const PersonTEI& l_data = cm_list_person[p_key];
    M1Store::Item_lv2* l_person = cm_person_by_key.value(p_key, nullptr);
    if(l_person == nullptr){
        // no label: the display text is made from the name fields (see PersonInterp::inTreeDisplayText())
        l_person = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "");
        l_person->setType(M1Env::PERS_TYPE_SIID);
        setPersNameFields(l_person, l_data.m_names.first());
        if(l_data.m_birth.length() > 0) l_person->setFieldEdge(l_data.m_birth, M1Env::PERS_BIRTH_DATE_SIID);
        if(l_data.m_death.length() > 0) l_person->setFieldEdge(l_data.m_death, M1Env::PERS_DEATH_DATE_SIID);
        l_person->setFieldEdge(p_key, M1Env::TEI_NAME_TERM_KEY_SIID);
        cm_person_by_key[p_key] = l_person;

        for(int i = 1; i < l_data.m_names.size(); i++) addAltPersName(l_person, l_data.m_names.at(i));
        qCDebug(g_cat_tei).noquote() << QString("New Person [%1] (%2 alternate name(s))").arg(p_key).arg(l_data.m_names.size() - 1);
    }
    else if(!cm_person_done.contains(p_key))
        mergePerson(l_person, l_data);
    // label + all the fields, for the person searches (e.g. "Add Author")
    if(!cm_person_done.contains(p_key)) l_person->updateSearchStringFromFields();
    cm_person_done.insert(p_key);
    return l_person;
}

/**
 * @brief Read an <org> (reader positioned on its start tag), nested <org>s included (directly in it or in a <listOrg>)
 *
 * <orgName> --> names (the first one is the main name), @type --> TETYP, @role --> ORGRL, <desc> / <p> --> ORGDS,
 * <event type="founding"> --> ORGFD, <event type="dissolution"> --> ORGDD (text of the event, or its dates, see
 * readPersonDate()), <location>, <placeName>, <settlement>, <region>, <country>, <address> --> ORGLC, <idno> --> ORGID
 * ("@type: value"), <note> --> ORGNT. The other elements are ignored. On return, the reader is on the </org> end tag.
 *
 * @param p_reader the XML reader
 * @return the organization
 */
M1MidPlane::OrgTEI M1MidPlane::TEIInterface::readOrg(QXmlStreamReader& p_reader){
    static const QSet<QString> ls_place_tags{"location", "placeName", "settlement", "region", "country", "address"};
    OrgTEI l_org;
    l_org.m_key = p_reader.attributes().value("xml:id").toString().trimmed();
    // field --> texts, joined below
    QMap<M1Env::SpecialItemID, QStringList> l_parts;
    l_parts[M1Env::TEI_TYPE_ATTR_SIID].append(p_reader.attributes().value("type").toString().simplified());
    l_parts[M1Env::ORG_ROLE_SIID].append(p_reader.attributes().value("role").toString().simplified());
    auto l_text = [&p_reader](){return p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();};
    while(p_reader.readNextStartElement()){
        const QString l_tag = p_reader.name().toString();
        const QString l_type = p_reader.attributes().value("type").toString().trimmed();
        if(l_tag == "orgName"){
            OrgNameTEI l_name;
            l_name.m_type = l_type;
            l_name.m_lang = p_reader.attributes().value("xml:lang").toString().trimmed();
            l_name.m_name = l_text();
            if(l_name.m_name.length() > 0) l_org.m_names.append(l_name);
        }
        else if(l_tag == "desc" || l_tag == "p") l_parts[M1Env::ORG_DESC_SIID].append(l_text());
        else if(l_tag == "event" && l_type == "founding") l_parts[M1Env::ORG_FOUNDED_SIID].append(readPersonDate(p_reader));
        else if(l_tag == "event" && l_type == "dissolution") l_parts[M1Env::ORG_DISSOLVED_SIID].append(readPersonDate(p_reader));
        else if(ls_place_tags.contains(l_tag)) l_parts[M1Env::ORG_LOCATION_SIID].append(l_text());
        else if(l_tag == "idno"){
            const QString l_value = l_text();
            if(l_value.length() > 0) l_parts[M1Env::ORG_IDNO_SIID].append(l_type.isEmpty() ? l_value : QString("%1: %2").arg(l_type, l_value));
        }
        else if(l_tag == "note") l_parts[M1Env::ORG_NOTE_SIID].append(l_text());
        else if(l_tag == "org") l_org.m_sub_orgs.append(readOrg(p_reader));
        else if(l_tag == "listOrg"){
            while(p_reader.readNextStartElement())
                if(p_reader.name() == QString("org")) l_org.m_sub_orgs.append(readOrg(p_reader));
                else p_reader.skipCurrentElement();
        }
        else{
            qCDebug(g_cat_tei).noquote() << QString("<org xml:id=\"%1\"> element <%2> ignored").arg(l_org.m_key, l_tag);
            p_reader.skipCurrentElement();
        }
    }
    for(auto l_it = l_parts.cbegin(); l_it != l_parts.cend(); ++l_it){
        QStringList l_values = l_it.value();
        l_values.removeAll(QString());
        const char* l_separator = (l_it.key() == M1Env::ORG_LOCATION_SIID || l_it.key() == M1Env::ORG_IDNO_SIID) ? ", " : " ";
        if(!l_values.isEmpty()) l_org.m_fields.append({l_it.key(), l_values.join(l_separator)});
    }
    return l_org;
}

/**
 * @brief Read the header <listOrg> (reader positioned on its start tag) into cm_list_org, and record the keys it defines, those
 * of the nested <org>s included (lexicon category: orgCategory()). The first definition of a key wins. On return, the reader
 * is positioned on the </listOrg> end tag.
 */
void M1MidPlane::TEIInterface::readListOrg(QXmlStreamReader& p_reader){
    while(p_reader.readNextStartElement()){
        if(p_reader.name() == QString("org")){
            cm_list_org.append(readOrg(p_reader));
            registerOrgKeys(cm_list_org.last(), cm_list_org.size() - 1);
        }
        else if(p_reader.name() == QString("listOrg")) readListOrg(p_reader);
        else p_reader.skipCurrentElement();
    }
    qCDebug(g_cat_tei).noquote() << QString("<listOrg> %1 top organization(s), %2 key(s)").arg(cm_list_org.size()).arg(cm_org_index.size());
}

/// records the keys of an <org> and of its nested <org>s (cm_org_index, cm_header_category). p_index: top <org> in cm_list_org
void M1MidPlane::TEIInterface::registerOrgKeys(const OrgTEI& p_org, const int p_index){
    if(p_org.m_key.length() > 0){
        if(!cm_org_index.contains(p_org.m_key)) cm_org_index[p_org.m_key] = p_index;
        if(!cm_header_category.contains(p_org.m_key)) cm_header_category[p_org.m_key] = orgCategory();
    }
    for(const OrgTEI& l_sub : p_org.m_sub_orgs) registerOrgKeys(l_sub, p_index);
}

/// forgets the organizations of the last file read (the nodes may have changed since: no stale Item pointers)
void M1MidPlane::TEIInterface::clearOrgData(){
    cm_list_org.clear();
    cm_org_index.clear();
    cm_org_done.clear();
    cm_org_entry_done.clear();
    cm_org_by_key.clear();
    cm_org_cache_loaded = false;
}

/**
 * @brief Fill cm_org_by_key from the existing organization nodes (ORGN_) having an NMTMK key, once per import
 */
void M1MidPlane::TEIInterface::loadOrgCache(){
    if(cm_org_cache_loaded) return;
    cm_org_by_key.clear();
    M1Store::Item_lv2* l_org_type = M1Store::Item_lv2::getExisting(M1Env::ORG_TYPE_SIID);
    for(M1Store::Item_lv2_iterator l_it = l_org_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            M1Store::Item_lv2* l_org = l_it.at()->getTarget_lv2();
            const QString l_key = l_org->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
            if(l_key.length() > 0) cm_org_by_key[l_key] = l_org;
        }
    cm_org_cache_loaded = true;
}

/**
 * @brief The node of an organization and those of its sub-organizations, created or completed from <listOrg> data
 *
 * An existing node (same key, or, without key, same name under the same parent) is completed, never overwritten: only its empty
 * fields are filled, the alternate names and sub-organizations it does not have are added. A sub-organization that already
 * belongs to an organization stays where it is.
 *
 * @param p_org the data
 * @param p_parent the organization it is a part of (nullptr for a top one)
 * @return the node, nullptr if there is neither name nor key
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::orgNode(const OrgTEI& p_org, M1Store::Item_lv2* p_parent){
    loadOrgCache();
    const QString l_name = p_org.m_names.isEmpty() ? QString() : p_org.m_names.first().m_name;
    if(l_name.isEmpty() && p_org.m_key.isEmpty()) return nullptr;

    M1Store::Item_lv2* l_org = p_org.m_key.isEmpty() ? nullptr : cm_org_by_key.value(p_org.m_key, nullptr);
    if(p_org.m_key.isEmpty() && p_parent != nullptr)
        for(M1Store::Item_lv2* l_sub : OrgInterp::subOrgs(p_parent))
            if(l_org == nullptr && QString(l_sub->text()) == l_name) l_org = l_sub;
    if(l_org == nullptr){
        l_org = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_name);
        l_org->setType(M1Env::ORG_TYPE_SIID);
        if(p_org.m_key.length() > 0){
            l_org->setFieldEdge(p_org.m_key, M1Env::TEI_NAME_TERM_KEY_SIID);
            cm_org_by_key[p_org.m_key] = l_org;
        }
        qCDebug(g_cat_tei).noquote() << QString("New organization [%1] %2").arg(p_org.m_key, l_name);
    }
    else if(QString(l_org->text()).trimmed().isEmpty() && l_name.length() > 0) l_org->setText_lv1(l_name);

    for(const auto& l_field : p_org.m_fields)
        if(l_org->getField(l_field.first).isEmpty()) l_org->setFieldEdge(l_field.second, l_field.first);

    // alternate names: ORGN_ nodes without key (see OrgInterp)
    auto l_signature = [](const QString& p_name, const QString& p_type, const QString& p_lang){return QStringList{p_name, p_type, p_lang}.join('|');};
    QSet<QString> l_existing;
    for(const M1Store::Item_lv2* l_alt : OrgInterp::alternateNames(l_org))
        l_existing.insert(l_signature(l_alt->text(), l_alt->getField(M1Env::TEI_TYPE_ATTR_SIID), l_alt->getField(M1Env::TEI_LANG_ATTR_SIID)));
    for(int i = 1; i < p_org.m_names.size(); i++){
        const OrgNameTEI& l_alt_name = p_org.m_names.at(i);
        const QString l_sig = l_signature(l_alt_name.m_name, l_alt_name.m_type, l_alt_name.m_lang);
        if(l_existing.contains(l_sig)) continue;
        l_existing.insert(l_sig);
        M1Store::Item_lv2* l_alt = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_alt_name.m_name);
        l_alt->setType(M1Env::ORG_TYPE_SIID);
        if(l_alt_name.m_type.length() > 0) l_alt->setFieldEdge(l_alt_name.m_type, M1Env::TEI_TYPE_ATTR_SIID);
        if(l_alt_name.m_lang.length() > 0) l_alt->setFieldEdge(l_alt_name.m_lang, M1Env::TEI_LANG_ATTR_SIID);
        l_alt->updateSearchStringFromFields();
        l_org->linkTo(l_alt, M1Env::EQUIVALENT_1_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    }
    l_org->updateSearchStringFromFields();

    // under its parent, unless it already belongs to an organization, or is the top one of its own parent (no cycles)
    if(p_parent != nullptr && OrgInterp::topOrg(l_org) == l_org && OrgInterp::topOrg(p_parent) != l_org)
        p_parent->linkTo(l_org, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    for(const OrgTEI& l_sub : p_org.m_sub_orgs) orgNode(l_sub, l_org);
    return l_org;
}

/**
 * @brief The organization node of a key defined in the <listOrg> of the current file. The whole top organization holding the key
 * is created, or completed, the first time one of its keys is met (see orgNode())
 * @param p_key @xml:id of an <org>, nested ones included
 * @return the node, nullptr if the key is not in <listOrg>
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::getOrgFromKey(const QString& p_key){
    if(!cm_org_index.contains(p_key)) return nullptr;
    const int l_index = cm_org_index.value(p_key);
    if(!cm_org_done.contains(l_index)){
        cm_org_done.insert(l_index);
        orgNode(cm_list_org.at(l_index), nullptr);
    }
    return cm_org_by_key.value(p_key, nullptr);
}

/**
 * @brief Attach an organization to its lexicon entry (entry --OWNS--> organization), whose label becomes prefix + name of the
 * organization. Nothing is linked if the entry already owns an organization
 */
void M1MidPlane::TEIInterface::attachOrg(M1Store::Item_lv2* p_entry, M1Store::Item_lv2* p_org){
    if(p_entry == nullptr || p_org == nullptr) return;
    if(isOrgEntry(p_entry)) return;
    p_entry->linkTo(p_org, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    p_entry->setText_lv1(QString("%1 %2").arg(lexiconLabelPrefix(orgCategory()), OrgInterp::displayName(p_org)));
}

/**
 * @brief Link a text to one of its authors (text --Written by--> Person)
 *
 * With a key: the existing Person having this key. Otherwise (or if there is none and the header does not define one): a Person
 * found or created by name (see getPersonOrg()).
 *
 * @param p_last_chance false: nothing is done if the body of the text may still create the Person of the key
 * @return true if the author was linked
 */
bool M1MidPlane::TEIInterface::linkTextAuthor(M1Store::Item_lv2* p_text, const QString& p_name, const QString& p_key, const bool p_last_chance){
    M1Store::Item_lv2* l_author = getPersonForAuthor(p_key);
    if(l_author == nullptr && !p_last_chance && cm_list_person.contains(p_key)) return false;
    // not cited in the body: created from its definition in <listPerson>
    if(l_author == nullptr) l_author = getPersonFromKey(p_key);
    if(l_author == nullptr) l_author = getPersonOrg(p_name, "Author", OrgOrPerson::Person, ReturnEntityOrRole::Entity);
    p_text->linkTo(l_author, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    return true;
}

/**
 * \defgroup TEILexicon Per-work lexicon built from the <name>/<term>/<author> elements of TEI texts
 *
 * Each work gets 10 lexicon folders (LEXFL), grouped under an ordinary folder "Lexicon": "terms" + "name-xxx" (xxx = one of the 9 name types of the TEI conventions).
 * Each key (NMTMK) met in a text of the work gets one lexicon entry (LEXEY) in the folder given by the header list defining
 * the key. Entries are linked to their occurrences (chunks) by OCCLX edges (OCCLY reciprocal), in order of appearance.
 * Person entries own the (shared) Person node of the key, those of the "people" category its (shared) organization node.
 * @ingroup TEI
 */
/**@{*/

/**
 * @brief label of the ordinary folder (FOLDR) grouping the lexicon folders of a work
 */
const QString& M1MidPlane::TEIInterface::lexiconRootLabel(){
    static const QString ls_label("Lexicon");
    return ls_label;
}

/**
 * @brief lexicon categories, in folder order: "term" + the 9 name types
 */
const QStringList& M1MidPlane::TEIInterface::lexiconCategories(){
    static const QStringList ls_categories{"term", "place", "deity", "artifact", "people", "event", "ruler", "source", "prophet", "scholar"};
    return ls_categories;
}

/**
 * @brief label of the LEXFL folder of a category ("terms", "name-place", ...)
 */
QString M1MidPlane::TEIInterface::lexiconFolderLabel(const QString& p_category){
    return p_category == "term" ? QString("terms") : QString("name-%1").arg(p_category);
}

/**
 * @brief label prefix of the entries of a category ("[term]", "[name/place]", ...)
 */
QString M1MidPlane::TEIInterface::lexiconLabelPrefix(const QString& p_category){
    return p_category == "term" ? QString("[term]") : QString("[name/%1]").arg(p_category);
}

/**
 * @brief key of a <name>, <term> or <author>: @xml:id if present, otherwise @ref without its leading '#'
 */
QString M1MidPlane::TEIInterface::nameTermKey(const QString& p_xml_id, const QString& p_ref){
    QString l_key = p_xml_id.trimmed();
    if(l_key.length() == 0){
        l_key = p_ref.trimmed();
        if(l_key.startsWith('#')) l_key.remove(0, 1);
    }
    return l_key;
}

/**
 * @brief key of a <term> without @xml:id / @ref, made from its text: each word capitalized (first letter), words joined
 * by '_', any character other than a letter, a combining mark, a digit, '-' or '.' replaced by '_' (runs of '_' collapsed,
 * none at either end). "_" prepended if the result does not begin with a letter (XML name rule)
 * @param p_text text of the <term> (whitespace-normalized here)
 * @return the key ("" if the text holds no usable character)
 */
QString M1MidPlane::TEIInterface::generatedTermKey(const QString& p_text){
    QStringList l_words = p_text.simplified().split(' ', Qt::SkipEmptyParts);
    for(QString& l_word : l_words) l_word[0] = l_word[0].toUpper();
    QString l_key;
    for(const QChar l_c : l_words.join('_'))
        l_key += (l_c.isLetterOrNumber() || l_c.isMark() || l_c == '-' || l_c == '.') ? l_c : QChar('_');
    static const QRegularExpression ls_underscores("_+");
    l_key.replace(ls_underscores, "_");
    while(l_key.startsWith('_')) l_key.remove(0, 1);
    while(l_key.endsWith('_')) l_key.chop(1);
    if(l_key.length() > 0 && !l_key.at(0).isLetter()) l_key.prepend('_');
    return l_key;
}

/**
 * @brief Pre-pass of loadTeiInternal(): quotation marks to strip from the inline <quote> elements (imported as <q>, whose
 * rendering adds the marks)
 *
 * A <quote> is inline unless its parent is a <cit>, a <div> or the <body> (those stay paragraph-level quotes). The marks
 * are stripped only if the text of the quote (sub-elements included, whitespace trimmed) both begins with an opening mark
 * (" “ ” « „) and ends with a closing one (" ” “ »). They are located by the character offset of the text runs (Characters
 * tokens) holding them, which is the same in loadTeiInternal()'s own reading of the file
 *
 * @param p_file_path the TEI file
 * @return character offset of a Characters token --> 1: strip its leading mark, 2: its trailing mark, 3: both
 */
QHash<qint64, int> M1MidPlane::TEIInterface::quoteMarkRuns(const QString& p_file_path){
    static const QString ls_openers = QStringLiteral("\"“”«„");
    static const QString ls_closers = QStringLiteral("\"”“»");
    QHash<qint64, int> l_ret;
    QFile l_file(p_file_path);
    if(!l_file.open(QIODevice::ReadOnly | QIODevice::Text)) return l_ret;
    QXmlStreamReader l_reader(&l_file);

    // open elements (names) + for each open inline <quote>: its depth, text, first/last non-blank run offsets
    QStringList l_elements;
    struct OpenQuote{ int m_depth; QString m_text; qint64 m_first = -1; qint64 m_last = -1; };
    QList<OpenQuote> l_quotes;
    while(!l_reader.atEnd()){
        QXmlStreamReader::TokenType l_tt = l_reader.readNext();
        if(l_tt == QXmlStreamReader::StartElement){
            const QString l_name = l_reader.name().toString();
            const QString l_parent = l_elements.isEmpty() ? QString() : l_elements.last();
            l_elements.append(l_name);
            if(l_name == "quote" && l_parent != "cit" && l_parent != "div" && l_parent != "body")
                l_quotes.append(OpenQuote{int(l_elements.size())});
        }
        else if(l_tt == QXmlStreamReader::EndElement){
            if(!l_quotes.isEmpty() && l_quotes.last().m_depth == l_elements.size()){
                const OpenQuote l_q = l_quotes.takeLast();
                const QString l_text = l_q.m_text.trimmed();
                if(l_text.length() >= 2 && ls_openers.contains(l_text.front()) && ls_closers.contains(l_text.back())){
                    l_ret[l_q.m_first] |= 1;
                    l_ret[l_q.m_last] |= 2;
                }
            }
            if(!l_elements.isEmpty()) l_elements.removeLast();
        }
        else if(l_tt == QXmlStreamReader::Characters && !l_quotes.isEmpty()){
            const QString l_run = l_reader.text().toString();
            // the run belongs to every open inline quote (nested ones included)
            for(OpenQuote& l_q : l_quotes){
                l_q.m_text += l_run;
                if(l_run.trimmed().length() > 0){
                    if(l_q.m_first < 0) l_q.m_first = l_reader.characterOffset();
                    l_q.m_last = l_reader.characterOffset();
                }
            }
        }
    }
    return l_ret;
}

/**
 * @brief Read a header list (reader positioned on its start tag) and record the category of the keys it defines in cm_header_category
 *
 * Entries are the children of the list (<place>, <event>, <object>, <bibl>) carrying the @xml:id, or, for <list>, the
 * first child of each <item> carrying one (<name>, <term>). The first definition of a key wins. On return, the reader is
 * positioned on the end tag of the list.
 *
 * @param p_reader the XML reader
 * @param p_list_tag the list tag (for messages)
 * @param p_category the lexicon category of its entries
 */
void M1MidPlane::TEIInterface::readHeaderList(QXmlStreamReader& p_reader, const QString& p_list_tag, const QString& p_category){
    int l_count = 0;
    while(p_reader.readNextStartElement()){
        QString l_key = p_reader.attributes().value("xml:id").toString().trimmed();
        if(p_reader.name() == QString("item")){
            while(p_reader.readNextStartElement()){
                if(l_key.length() == 0) l_key = p_reader.attributes().value("xml:id").toString().trimmed();
                p_reader.skipCurrentElement();
            }
        }
        else p_reader.skipCurrentElement();

        if(l_key.length() == 0) continue;
        if(cm_header_category.contains(l_key))
            qCDebug(g_cat_tei).noquote() << QString("<%1> key [%2] already defined as %3 (first one kept)")
                                                .arg(p_list_tag).arg(l_key).arg(cm_header_category[l_key]);
        else{
            cm_header_category[l_key] = p_category;
            l_count += 1;
        }
    }
    qCDebug(g_cat_tei).noquote() << QString("<%1> %2 %3 key(s)").arg(p_list_tag).arg(l_count).arg(p_category);
}

/**
 * @brief Read-only pass over a TEI file, before anything is written to the graph
 *
 * Reads the header lists (cm_list_person, cm_header_category) and checks that the file can be imported. Errors (the import
 * is aborted, all of them listed on stdout):
 * - the text <title> or the work <title> has no composite @xml:id (key_GUID), or a text with this @xml:id has already been imported
 * - an element taking a GUID (see isGuidTag()) has no @xml:id of the form "_" + GUID, or one already used in the file
 * - a <name>, <term> or <author> (header authors included) has an @xml:id: it belongs in the header lists; a <term> has no @ref
 * - no <monogr>/<title> (the lexicon belongs to the work)
 * - a @ref of a <name>, <term> or <author> holds several keys
 * - the key of a <name> or <term> is neither defined in the header lists nor already in the lexicon of the work
 * - a key is defined in <listPerson> with a @type which is not a lexicon category
 *
 * - an <entry> of a <div type="lexicon"> has no @xml:id
 * - lexicon-only file (all children of <body> are <div type="lexicon"> or <div type="bibliography">, cm_lexicon_only):
 *   its work does not exist, or senses carrying its @xml:id (TEXID) already exist in the lexicon of the work
 *
 * Warnings (stdout):
 * - <author> keys neither in <listPerson> nor in the lexicon of the work (chunk created, no lexicon entry)
 * - <entry> keys with no lexicon entry in the work (senses skipped)
 *
 * <div type="bibliography"> is ignored
 *
 * @param p_file_path the TEI file
 * @return the @xml:id of the text <title>
 */
QString M1MidPlane::TEIInterface::preScan(const QString& p_file_path){
    cm_errors.clear();
    QFile l_fin_tei(p_file_path);
    if (!l_fin_tei.open(QIODevice::ReadOnly | QIODevice::Text))
        throw M1Env::M1Exception(QString("Failed to open file for reading: %1").arg(l_fin_tei.errorString()), 1042);
    QXmlStreamReader l_reader(&l_fin_tei);

    cm_list_person.clear();
    cm_person_done.clear();
    cm_header_category.clear();
    // Person nodes may have been created/changed since the last import
    cm_person_cache_loaded = false;
    clearOrgData();

    QStringList l_errors;
    QString l_text_xml_id;
    bool l_found_title = false;
    QString l_work_title;
    QString l_work_subtitle;
    QString l_work_key;
    QList<std::pair<QString, QString>> l_work_authors;
    bool l_in_header = true;
    // (tag, key, line) of the <name>, <term> and <author> elements of the text
    QList<std::tuple<QString, QString, qint64>> l_body_keys;
    // (key, line) of the <entry> elements of a <div type="lexicon">
    QList<std::pair<QString, qint64>> l_entry_keys;
    // <body> structure: lexicon-only file = all children of <body> are <div type="lexicon"> or <div type="bibliography">
    bool l_in_body = false;
    int l_body_depth = 0;
    bool l_has_lexicon = false;
    bool l_has_text = false;
    // <text> structure: text and the elements the importer turns into nodes (ls_content_tags) must be inside a <div> or a
    // <div>-like element (divLikeTags()); otherwise the importer has no container to put them in. Per open element below
    // <text>: is it a container, + number of open containers
    bool l_in_text = false;
    QList<bool> l_text_open;     // per open element below <text>: is it a container
    int l_containers = 0;
    int l_structure_errors = 0;
    // GUIDs and keys (see m1C_tei_ids.cpp). Not checked in append mode: AI answers carry neither GUIDs nor new keys
    QMap<QString, int> l_id_error_counts;
    QSet<QString> l_guids;
    auto l_id_error = [&](const QString& p_kind, const QString& p_message, qint64 p_line){
        if(l_id_error_counts[p_kind]++ < 5) l_errors.append(QString("line %1: %2").arg(p_line).arg(p_message));
    };
    auto l_structure_error = [&](const QString& p_what, qint64 p_line){
        if(l_structure_errors++ < 5)
            l_errors.append(QString("line %1: %2 outside any <div>: text must be inside a <div> (or <front>, <back>, <titlePage>, ...)")
                                .arg(p_line).arg(p_what));
    };
    // elements for which the importer creates nodes under the current container (the others are ignored, only their text counts)
    static const QSet<QString> ls_content_tags{
        "p", "quote", "list", "item", "table", "row", "cell", "figure", "eg", "head", "lg", "l", "note", "cit", "bibl", "q",
        "name", "term", "title", "hi", "foreign", "span", "formula", "code",
        "publisher", "date", "pubPlace", "citedRange", "biblScope", "ref", "author"};

    static const QMap<QString, QString> ls_list_category{
        {"listPlace", "place"}, {"listEvent", "event"}, {"listObject", "artifact"}, {"listBibl", "source"}};

    while(!l_reader.atEnd()){
        QXmlStreamReader::TokenType l_tt = l_reader.readNext();
        // structure of <text> (see l_text_open)
        if(!l_in_header && l_tt == QXmlStreamReader::StartElement && l_reader.name() == QString("text") && !l_in_text){
            l_in_text = true;
            continue;
        }
        if(l_in_text){
            if(l_tt == QXmlStreamReader::EndElement){
                if(l_text_open.isEmpty()) l_in_text = false;     // </text>
                else if(l_text_open.takeLast()) l_containers--;
            }
            else if(l_tt == QXmlStreamReader::StartElement){
                const QString l_name = l_reader.name().toString();
                const bool l_container = l_name == "div" || divLikeTags().contains(l_name);
                if(l_containers == 0 && (ls_content_tags.contains(l_name) || titlePageTags().contains(l_name)))
                    l_structure_error(QString("<%1>").arg(l_name), l_reader.lineNumber());
                l_text_open.append(l_container);
                if(l_container) l_containers++;

                const QString l_xml_id = l_reader.attributes().value("xml:id").toString().trimmed();
                if(cm_append_root == nullptr && isGuidTag(l_name)){
                    const QString l_guid = guidFromXmlId(l_xml_id);
                    if(l_xml_id.isEmpty()) l_id_error("no guid", QString("<%1> has no @xml:id").arg(l_name), l_reader.lineNumber());
                    else if(l_guid.isEmpty())
                        l_id_error("not guid", QString("<%1 xml:id=\"%2\">: not \"_\" + GUID").arg(l_name, l_xml_id), l_reader.lineNumber());
                    else if(l_guids.contains(l_guid))
                        l_id_error("dup guid", QString("<%1 xml:id=\"%2\">: GUID already used in this file").arg(l_name, l_xml_id), l_reader.lineNumber());
                    l_guids.insert(l_guid);
                }
                else if(cm_append_root == nullptr && isKeyedTag(l_name)){
                    if(l_xml_id.length() > 0)
                        l_id_error("key id", QString("<%1 xml:id=\"%2\">: in the text, keys go in @ref (the @xml:id is in the header list)")
                                                 .arg(l_name, l_xml_id), l_reader.lineNumber());
                    else if(l_name == "term" && l_reader.attributes().value("ref").trimmed().isEmpty())
                        l_id_error("no ref", "<term> without @ref", l_reader.lineNumber());
                }
            }
            else if(l_tt == QXmlStreamReader::Characters && l_containers == 0 && !l_reader.isWhitespace())
                l_structure_error(QString("text \"%1\"").arg(M1Store::StorageStatic::maxLengthChop(l_reader.text().toString().simplified(), 40)),
                                  l_reader.lineNumber());
        }
        if(l_tt == QXmlStreamReader::EndElement && l_reader.name() == QString("teiHeader")){
            l_in_header = false;
            continue;
        }
        if(l_tt == QXmlStreamReader::EndElement && l_in_body){
            if(l_reader.name() == QString("body")) l_in_body = false;
            else l_body_depth--;
            continue;
        }
        if(l_tt != QXmlStreamReader::StartElement) continue;
        QString l_tag = l_reader.name().toString();
        if(l_in_body){
            QString l_div_type = l_tag == "div" ? l_reader.attributes().value("type").toString() : QString();
            if(l_body_depth == 0){
                if(l_div_type == "lexicon") l_has_lexicon = true;
                else if(l_div_type != "bibliography") l_has_text = true;
            }
            // the bibliography is skipped below (end tag consumed)
            if(l_div_type != "bibliography") l_body_depth++;
        }
        else if(!l_in_header && l_tag == "body") l_in_body = true;

        if(l_in_header){
            if(l_tag == "monogr") readMonogr(l_reader, l_work_title, l_work_subtitle, l_work_key, l_work_authors, &l_errors);
            else if(l_tag == "author" && cm_append_root == nullptr && l_reader.attributes().hasAttribute("xml:id"))
                l_errors.append(QString("line %1: header <author xml:id=\"%2\">: its key goes in @ref, its @xml:id in <listPerson>")
                                    .arg(l_reader.lineNumber()).arg(l_reader.attributes().value("xml:id").toString()));
            else if(l_tag == "listPerson"){
                readListPerson(l_reader);
                for(auto l_it = cm_list_person.constBegin(); l_it != cm_list_person.constEnd(); ++l_it)
                    if(!cm_header_category.contains(l_it.key())) cm_header_category[l_it.key()] = l_it.value().m_type;
            }
            else if(l_tag == "listOrg") readListOrg(l_reader);
            else if(ls_list_category.contains(l_tag)) readHeaderList(l_reader, l_tag, ls_list_category[l_tag]);
            else if(l_tag == "list"){
                QString l_type = l_reader.attributes().value("type").toString().trimmed();
                if(lexiconCategories().contains(l_type)) readHeaderList(l_reader, QString("list type=\"%1\"").arg(l_type), l_type);
                else l_reader.skipCurrentElement();
            }
            else if(l_tag.startsWith("list")) l_reader.skipCurrentElement();
            // text title (same as the one retained by loadTeiInternal(): first <title> with no @type or @type="main")
            else if(l_tag == "title" && !l_found_title){
                QString l_type = l_reader.attributes().value("type").toString();
                if(l_type == "main" || l_type.length() == 0){
                    l_text_xml_id = l_reader.attributes().value("xml:id").toString().trimmed();
                    l_found_title = true;
                }
            }
        }
        // <div type="bibliography">: ignored for the moment
        else if(l_tag == "div" && l_reader.attributes().value("type") == QString("bibliography")){
            l_reader.skipCurrentElement();
            // its end tag is consumed here: closed for the structure check too
            if(l_in_text && !l_text_open.isEmpty() && l_text_open.takeLast()) l_containers--;
        }
        // <entry> of a <div type="lexicon">: its senses go to the lexicon entry of its @xml:id (see loadLexiconDiv())
        else if(l_tag == "entry"){
            QString l_key = l_reader.attributes().value("xml:id").toString().trimmed();
            if(l_key.length() == 0) l_errors.append(QString("line %1: <entry> without @xml:id").arg(l_reader.lineNumber()));
            else l_entry_keys.append({l_key, l_reader.lineNumber()});
        }
        else if(l_tag == "name" || l_tag == "term" || l_tag == "author"){
            QString l_ref = l_reader.attributes().value("ref").toString().trimmed();
            if(l_ref.contains(QRegularExpression("\\s")))
                l_errors.append(QString("line %1: <%2 ref=\"%3\"> holds several keys").arg(l_reader.lineNumber()).arg(l_tag).arg(l_ref));
            else{
                QString l_key = nameTermKey(l_reader.attributes().value("xml:id").toString(), l_ref);
                if(l_key.length() > 0) l_body_keys.append({l_tag, l_key, l_reader.lineNumber()});
            }
        }
    }
    if(l_reader.hasError())
        l_errors.append(QString("XML error line %1: %2").arg(l_reader.lineNumber()).arg(l_reader.errorString()));

    // text identity (not in append mode: the text already exists, see appendToText())
    if(cm_append_root != nullptr){}
    else if(l_text_xml_id.length() == 0)
        l_errors.append("the text <title> has no @xml:id");
    else if(!isCompositeKey(l_text_xml_id))
        l_errors.append(QString("the @xml:id of the text <title>, \"%1\", is not of the form key_GUID").arg(l_text_xml_id));
    else{
        M1Store::Item_lv2* l_texts_type = M1Store::Item_lv2::getExisting(M1Env::TEXT_SIID);
        for(M1Store::Item_lv2_iterator l_it = l_texts_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && l_it.at()->isOfType(M1Env::ITO_SIID) &&
                l_it.at()->getTarget_lv2()->getField(M1Env::TEI_XMLID_ATTR_SIID) == l_text_xml_id){
                l_errors.append(QString("a text with @xml:id \"%1\" has already been imported").arg(l_text_xml_id));
                break;
            }
    }

    // work and its existing lexicon entries
    cm_lexicon_only = l_has_lexicon && !l_has_text;
    if(l_work_title.length() == 0 && cm_append_root == nullptr) l_errors.append("no <monogr>/<title>: unknown work, the lexicon cannot be built");
    else if(cm_append_root == nullptr && !isCompositeKey(l_work_key))
        l_errors.append(QString("the @xml:id of the work <title>, \"%1\", is not of the form key_GUID").arg(l_work_key));
    for(auto l_it = l_id_error_counts.cbegin(); l_it != l_id_error_counts.cend(); ++l_it)
        if(l_it.value() > 5) l_errors.append(QString("... and %1 more error(s) of the same kind (%2)").arg(l_it.value() - 5).arg(l_it.key()));
    if(!l_id_error_counts.isEmpty() || (cm_append_root == nullptr && l_text_xml_id.length() > 0 && !isCompositeKey(l_text_xml_id)))
        l_errors.append("file not in the current TEI format: convert it with \"XML TEI Imports/update_tei_ids.py\"");
    M1Store::Item_lv2* l_work = cm_append_root != nullptr ? nullptr : findWork(l_work_title, l_work_key);
    loadLexicon(l_work, false);

    // lexicon-only file: no text node --> it is the senses which carry the @xml:id of the file (see loadLexiconDiv())
    if(cm_lexicon_only && l_text_xml_id.length() > 0){
        if(l_work == nullptr)
            l_errors.append(QString("lexicon-only file: work \"%1\" not found (its texts must be imported first)").arg(l_work_title));
        bool l_found = false;
        for(M1Store::Item_lv2* l_entry : std::as_const(cm_lex_entries)){
            for(M1Store::Item_lv2_iterator l_it = l_entry->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
                if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
                    l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_SENSE_SIID) &&
                    l_it.at()->getTarget_lv2()->getField(M1Env::TEI_XMLID_ATTR_SIID) == l_text_xml_id){
                    l_found = true;
                    break;
                }
            if(l_found) break;
        }
        if(l_found) l_errors.append(QString("the lexicon of a file with @xml:id \"%1\" has already been imported").arg(l_text_xml_id));
    }

    // keys of the text
    QSet<QString> l_reported;
    QStringList l_warnings;
    for(const auto& [l_tag, l_key, l_line] : l_body_keys){
        if(l_reported.contains(l_key)) continue;
        QString l_category = cm_header_category.value(l_key);
        if(l_category.length() > 0 && !lexiconCategories().contains(l_category)){
            l_errors.append(QString("line %1: <%2> key [%3] has header type \"%4\", which is not a lexicon category")
                                .arg(l_line).arg(l_tag).arg(l_key).arg(l_category));
            l_reported.insert(l_key);
        }
        else if(l_category.length() == 0 && !cm_lex_entries.contains(l_key)){
            // defined in <listPerson> without a @type: not a lexicon entry, nothing to report
            if(l_tag == "author" && cm_header_category.contains(l_key)){}
            else if(l_tag == "author")
                l_warnings.append(QString("line %1: <author> key [%2] is not in <listPerson>: no lexicon entry").arg(l_line).arg(l_key));
            else if(cm_append_root != nullptr)
                l_errors.append(QString("line %1: <%2> key [%3] is not one of the lexicon keys that may be used here")
                                    .arg(l_line).arg(l_tag).arg(l_key));
            else
                l_errors.append(QString("line %1: <%2> key [%3] is neither defined in the header nor in the lexicon of the work")
                                    .arg(l_line).arg(l_tag).arg(l_key));
            l_reported.insert(l_key);
        }
    }

    // lexicon definitions: entries with no lexicon entry in the work are skipped
    for(const auto& [l_key, l_line] : l_entry_keys)
        if(!cm_lex_entries.contains(l_key))
            l_warnings.append(QString("line %1: <entry xml:id=\"%2\"> has no lexicon entry in the work: senses skipped").arg(l_line).arg(l_key));

    for(const QString& l_warning : l_warnings) printf("WARNING: %s\n", l_warning.toUtf8().constData());
    cm_warnings.append(l_warnings);
    for(const QString& l_error : l_errors) printf("ERROR: %s\n", l_error.toUtf8().constData());
    fflush(stdout);
    cm_errors = l_errors;
    if(l_errors.size() > 0)
        throw M1Env::M1Exception(QString("%1: %2 error(s), import aborted").arg(p_file_path).arg(l_errors.size()), 1043);

    return l_text_xml_id;
}

/**
 * @brief Find the lexicon folders and entries of a work (cm_lex_folders, cm_lex_entries)
 *
 * The 10 lexicon folders (LEXFL) are grouped under an ordinary folder (FOLDR) labelled "Lexicon", right below the auto edge of the work:
 * work --OWNS--> "Lexicon" (FOLDR) --OWNS--> "terms", "name-place", ... (LEXFL). The grouping folder is the first FOLDR
 * child of the work owning LEXFL folders, or else the first one labelled "Lexicon"
 *
 * @param p_work the work (nothing found if nullptr)
 * @param p_create_folders true --> missing folders (grouping folder and lexicon folders) are created, in category order
 */
void M1MidPlane::TEIInterface::loadLexicon(M1Store::Item_lv2* p_work, bool p_create_folders){
    cm_lex_folders.clear();
    cm_lex_entries.clear();
    if(p_work == nullptr){
        // append mode: no work, only the known entries of appendToText() (no folder: no entry can be created)
        if(cm_append_root != nullptr) cm_lex_entries = cm_append_entries;
        return;
    }

    auto l_owns_lexfl = [](M1Store::Item_lv2* p_item){
        for(M1Store::Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
                l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_FOLDR_SIID))
                return true;
        return false;
    };

    // grouping folder
    M1Store::Item_lv2* l_lexicon_root = nullptr;
    M1Store::Item_lv2* l_labelled = nullptr;
    for(M1Store::Item_lv2_iterator l_it = p_work->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
            l_it.at()->getTarget_lv2()->isOfType(M1Env::FOLDER_SIID)){
            M1Store::Item_lv2* l_folder = l_it.at()->getTarget_lv2();
            if(l_owns_lexfl(l_folder)){
                l_lexicon_root = l_folder;
                break;
            }
            if(l_labelled == nullptr && QString(l_folder->text()) == lexiconRootLabel()) l_labelled = l_folder;
        }
    if(l_lexicon_root == nullptr) l_lexicon_root = l_labelled;
    if(l_lexicon_root == nullptr){
        if(!p_create_folders) return;
        l_lexicon_root = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, lexiconRootLabel().toUtf8().constData());
        l_lexicon_root->setType(M1Env::FOLDER_SIID);
        // ascending edge (BLNGS) above the auto edge of the folder, descending one (OWNS) below that of the work
        l_lexicon_root->linkTo(p_work, M1Env::BLNGS_SIID, M1Store::InsertionPoint::at_top, M1Store::InsertionPoint::below_auto);
    }

    for(M1Store::Item_lv2_iterator l_it = l_lexicon_root->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
            l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_FOLDR_SIID)){
            M1Store::Item_lv2* l_folder = l_it.at()->getTarget_lv2();
            for(const QString& l_category : lexiconCategories())
                if(QString(l_folder->text()) == lexiconFolderLabel(l_category) && !cm_lex_folders.contains(l_category))
                    cm_lex_folders[l_category] = l_folder;
        }

    if(p_create_folders)
        // reverse order + right below the auto edge --> category order at the top of the grouping folder (below its auto edge)
        for(int i = lexiconCategories().size() - 1; i >= 0; i--){
            const QString& l_category = lexiconCategories().at(i);
            if(cm_lex_folders.contains(l_category)) continue;
            M1Store::Item_lv2* l_folder = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, lexiconFolderLabel(l_category).toUtf8().constData());
            l_folder->setType(M1Env::LEXICON_FOLDR_SIID);
            l_folder->linkTo(l_lexicon_root, M1Env::BLNGS_SIID, M1Store::InsertionPoint::at_top, M1Store::InsertionPoint::below_auto);
            cm_lex_folders[l_category] = l_folder;
        }

    for(M1Store::Item_lv2* l_folder : cm_lex_folders)
        for(M1Store::Item_lv2_iterator l_it = l_folder->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && l_it.at()->isOfType(M1Env::OWNS_SIID) && l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_ENTRY_SIID)){
                M1Store::Item_lv2* l_entry = l_it.at()->getTarget_lv2();
                QString l_key = l_entry->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
                if(l_key.length() > 0) cm_lex_entries[l_key] = l_entry;
            }
    qCDebug(g_cat_tei).noquote() << QString("Lexicon: %1 folder(s), %2 existing entry(ies)").arg(cm_lex_folders.size()).arg(cm_lex_entries.size());
}

/**
 * @brief true if the lexicon entry owns a node of a type
 */
bool M1MidPlane::TEIInterface::ownsNodeOfType(const M1Store::Item_lv2* p_entry, const M1Env::SpecialItemID p_type){
    for(M1Store::Item_lv2_iterator l_it = p_entry->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) && l_it.at()->getTarget_lv2()->isOfType(p_type))
            return true;
    return false;
}

/**
 * @brief true if the lexicon entry owns a Person node (its label is then made from the Person names, not from the text)
 */
bool M1MidPlane::TEIInterface::isPersonEntry(const M1Store::Item_lv2* p_entry){return ownsNodeOfType(p_entry, M1Env::PERS_TYPE_SIID);}

/**
 * @brief true if the lexicon entry owns an organization node (its label is then made from the name of the organization)
 */
bool M1MidPlane::TEIInterface::isOrgEntry(const M1Store::Item_lv2* p_entry){return ownsNodeOfType(p_entry, M1Env::ORG_TYPE_SIID);}

/**
 * @brief Register an occurrence (chunk) of a key in the lexicon of the current work
 *
 * The entry of the key is created if it does not exist yet (folder given by the header category of the key, label = category
 * prefix, completed by updateLexiconLabel() for non-person entries). Person entries (key in <listPerson>, not a deity) own the
 * Person node of the key (created if no Person has this key, otherwise shared); their label (prefix + Person names) is
 * refreshed the first time the key is met in an import, after the Person node has been completed with the <listPerson> data.
 * Entries of the "people" category whose key is in a <listOrg> own the organization node of the key in the same way; it is also
 * attached to the entries created before these nodes existed (see attachOrg()).
 * The language of the entry is that of the first occurrence having an @xml:lang. The occurrence is linked to the entry
 * (entry --OCCLX--> chunk, OCCLY reciprocal), after the previous ones.
 *
 * @param p_chunk the <name>, <term> or <author> chunk
 * @param p_key its key ("" --> nothing done)
 * @param p_lang its @xml:lang ("" if none)
 * @param p_default_category category of the key if the header does not define one (generated <term> keys: "term")
 * @return the entry, or nullptr if none (no key, or <author> with no <listPerson> data, see preScan())
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::lexiconOccurrence(M1Store::Item_lv2* p_chunk, const QString& p_key, const QString& p_lang,
                                                            const QString& p_default_category){
    if(p_key.length() == 0) return nullptr;
    // no work (append mode): only an occurrence of a known entry (see appendToText()), which is left as it is
    if(cm_work == nullptr){
        M1Store::Item_lv2* l_known = cm_lex_entries.value(p_key, nullptr);
        if(l_known != nullptr)
            l_known->linkTo(p_chunk, M1Env::LEXICON_OOCUR_DOWN_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
        return l_known;
    }

    QString l_category = cm_header_category.value(p_key);
    if(l_category.isEmpty()) l_category = p_default_category;
    bool l_has_person_data = cm_list_person.contains(p_key) && l_category != "deity";

    M1Store::Item_lv2* l_entry = cm_lex_entries.value(p_key, nullptr);
    bool l_new = (l_entry == nullptr);
    if(l_new){
        if(!cm_lex_folders.contains(l_category)) return nullptr;
        l_entry = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, lexiconLabelPrefix(l_category).toUtf8().constData());
        l_entry->setType(M1Env::LEXICON_ENTRY_SIID);
        l_entry->setFieldEdge(p_key, M1Env::TEI_NAME_TERM_KEY_SIID);
        // entries in order of appearance in their folder
        l_entry->linkTo(cm_lex_folders[l_category], M1Env::BLNGS_SIID, M1Store::InsertionPoint::at_top, M1Store::InsertionPoint::at_bottom);
        cm_lex_entries[p_key] = l_entry;
        qCDebug(g_cat_tei).noquote() << QString("New lexicon entry [%1] in %2").arg(p_key).arg(lexiconFolderLabel(l_category));
    }

    if(l_has_person_data && !cm_person_done.contains(p_key) && (l_new || isPersonEntry(l_entry))){
        // created, or completed with the <listPerson> data of this file
        M1Store::Item_lv2* l_person = getPersonFromKey(p_key);
        if(l_new) l_entry->linkTo(l_person, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
        QString l_label = QString(l_entry->text());
        QString l_prefix = l_label.left(l_label.indexOf(']') + 1);
        l_entry->setText_lv1(QString("%1 %2").arg(l_prefix).arg(M1MidPlane::PersonInterp::namesText(l_person)));
    }

    // organization: attached, or completed with the <listOrg> data of this file
    if(!l_has_person_data && l_category == orgCategory() && cm_org_index.contains(p_key) && !cm_org_entry_done.contains(p_key) &&
       QString(l_entry->text()).startsWith(lexiconLabelPrefix(orgCategory()))){
        cm_org_entry_done.insert(p_key);
        attachOrg(l_entry, getOrgFromKey(p_key));
    }

    if(p_lang.length() > 0 && l_entry->getField(M1Env::TEI_LANG_ATTR_SIID).length() == 0)
        l_entry->setFieldEdge(p_lang, M1Env::TEI_LANG_ATTR_SIID);

    l_entry->linkTo(p_chunk, M1Env::LEXICON_OOCUR_DOWN_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    return l_entry;
}

/**
 * @brief the work a TEI node belongs to: its text (first TEXT_ ancestor through the OWNS edges, the node itself included),
 * then the work this text belongs to (text --BLNGS--> work)
 * @return the work, or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::workOf(M1Store::Item_lv2* p_node){
    QSet<M1Env::ItemID> l_seen;
    M1Store::Item_lv2* l_cur = p_node;
    while(l_cur != nullptr && !l_seen.contains(l_cur->item_id())){
        l_seen.insert(l_cur->item_id());
        if(l_cur->isOfType(M1Env::TEXT_SIID)){
            for(M1Store::Item_lv2_iterator l_it = l_cur->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
                if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID) &&
                   l_it.at()->getTarget_lv2()->isOfType(M1Env::WORKS_SIID))
                    return l_it.at()->getTarget_lv2();
            return nullptr;
        }
        // parent: origin of the live OWNS edge leading to l_cur (= target of l_cur's BLNGS reciprocal)
        M1Store::Item_lv2* l_parent = nullptr;
        for(M1Store::Item_lv2_iterator l_it = l_cur->getIteratorAuto(); !l_it.beyondEnd() && l_parent == nullptr; l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID) && l_it.at()->hasReciprocal() &&
               l_it.at()->getReciprocalEdge_lv2()->isOfType(M1Env::OWNS_SIID))
                l_parent = l_it.at()->getTarget_lv2();
        l_cur = l_parent;
    }
    return nullptr;
}

/**
 * @brief all the lexicon entries of a work (key, category, label), in folder (category) order then entry order.
 * Nothing is created (no folders --> empty list)
 */
QList<M1MidPlane::TEIInterface::LexiconKey> M1MidPlane::TEIInterface::lexiconKeys(M1Store::Item_lv2* p_work){
    QList<LexiconKey> l_ret;
    loadLexicon(p_work, false);
    for(const QString& l_category : lexiconCategories()){
        M1Store::Item_lv2* l_folder = cm_lex_folders.value(l_category, nullptr);
        if(l_folder == nullptr) continue;
        for(M1Store::Item_lv2_iterator l_it = l_folder->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
               l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_ENTRY_SIID)){
                M1Store::Item_lv2* l_entry = l_it.at()->getTarget_lv2();
                QString l_key = l_entry->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
                if(l_key.length() > 0) l_ret.append(LexiconKey{l_key, l_category, QString(l_entry->text())});
            }
    }
    cm_lex_folders.clear();
    cm_lex_entries.clear();
    return l_ret;
}

/**
 * @brief editor counterpart of lexiconOccurrence(): registers a new <name>/<term> chunk as an occurrence of a key of a work
 *
 * The lexicon folders of the work are created if needed. If the key has no entry yet, it is created in the folder of
 * p_category (label = category prefix, no Person node: those only come from a <listPerson>). The language of the entry is
 * set if it has none; the occurrence is linked after the previous ones (entry --OCCLX--> chunk, OCCLY reciprocal) and the
 * label of a non-person entry is updated with p_text (see updateLexiconLabel())
 *
 * p_entity (editor, "Add to Lexicon" on a new person or organization key, see existingPerson() / createPerson(), existingOrg() /
 * createOrg()): Person or organization node owned by the entry if the entry is created here; the label of the entry is then
 * prefix + its name(s) (as in the importer)
 * @return the entry (nullptr if p_work is nullptr, p_key is empty or p_category is unknown)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::addLexiconOccurrence(M1Store::Item_lv2* p_work, M1Store::Item_lv2* p_chunk, const QString& p_key,
                                                                const QString& p_category, const QString& p_lang, const QString& p_text,
                                                                M1Store::Item_lv2* p_entity){
    if(p_work == nullptr || p_key.length() == 0) return nullptr;
    loadLexicon(p_work, true);
    M1Store::Item_lv2* l_entry = cm_lex_entries.value(p_key, nullptr);
    if(l_entry == nullptr){
        if(!cm_lex_folders.contains(p_category)){
            cm_lex_folders.clear();
            cm_lex_entries.clear();
            return nullptr;
        }
        l_entry = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, lexiconLabelPrefix(p_category));
        l_entry->setType(M1Env::LEXICON_ENTRY_SIID);
        l_entry->setFieldEdge(p_key, M1Env::TEI_NAME_TERM_KEY_SIID);
        l_entry->linkTo(cm_lex_folders[p_category], M1Env::BLNGS_SIID, M1Store::InsertionPoint::at_top, M1Store::InsertionPoint::at_bottom);
        if(p_entity != nullptr && p_entity->isOfType(M1Env::ORG_TYPE_SIID)) attachOrg(l_entry, p_entity);
        else if(p_entity != nullptr){
            l_entry->linkTo(p_entity, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
            l_entry->setText_lv1(QString("%1 %2").arg(lexiconLabelPrefix(p_category)).arg(M1MidPlane::PersonInterp::namesText(p_entity)));
        }
        qCDebug(g_cat_tei).noquote() << QString("New lexicon entry [%1] in %2 (editor)%3").arg(p_key).arg(lexiconFolderLabel(p_category))
                                            .arg(p_entity != nullptr ? " with its Person or organization" : "");
    }
    if(p_lang.length() > 0 && l_entry->getField(M1Env::TEI_LANG_ATTR_SIID).length() == 0)
        l_entry->setFieldEdge(p_lang, M1Env::TEI_LANG_ATTR_SIID);
    l_entry->linkTo(p_chunk, M1Env::LEXICON_OOCUR_DOWN_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    updateLexiconLabel(l_entry, p_text);
    cm_lex_folders.clear();
    cm_lex_entries.clear();
    return l_entry;
}

/**
 * @brief The existing Person node having this key (NMTMK), shared by the lexicon entries of all the works (nullptr if none)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::existingPerson(const QString& p_key){
    cm_person_cache_loaded = false;
    loadPersonCache();
    M1Store::Item_lv2* l_ret = cm_person_by_key.value(p_key, nullptr);
    cm_person_by_key.clear();
    cm_person_cache_loaded = false;
    return l_ret;
}

/**
 * @brief Reads a TEI <person> element (as found in a header <listPerson>), e.g. obtained from Gemini by the editor
 * ("Add to Lexicon" on a new person key). Nothing is written (see createPerson())
 *
 * The <person> element is looked for in p_person_xml (anything around it, such as markdown fences, is ignored); its @xml:id is
 * replaced by p_key. It is read exactly as a <listPerson> entry of an import (readListPerson()).
 *
 * @param p_key key (NMTMK) of the person
 * @param p_person_xml text containing the <person> element
 * @param p_person [out] the person data
 * @param p_error [out] why the element could not be read
 * @return true if the element was read and has at least one <persName>
 */
bool M1MidPlane::TEIInterface::parsePersonTei(const QString& p_key, const QString& p_person_xml, PersonTEI& p_person, QString& p_error){
    static const QRegularExpression ls_re_person(R"(<person\b[^>]*>.*</person\s*>)", QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression ls_re_open(R"(^<person\b([^>]*)>)");
    static const QRegularExpression ls_re_id(R"(\sxml:id\s*=\s*("[^"]*"|'[^']*'))");
    QRegularExpressionMatch l_match = ls_re_person.match(p_person_xml);
    if(!l_match.hasMatch()){
        p_error = "no <person> element found in the answer";
        return false;
    }
    QString l_xml = l_match.captured(0);
    QRegularExpressionMatch l_open = ls_re_open.match(l_xml);
    QString l_attributes = l_open.captured(1);
    l_attributes.remove(ls_re_id);
    l_xml.replace(0, l_open.capturedLength(), QString("<person xml:id=\"%1\"%2>").arg(p_key.toHtmlEscaped()).arg(l_attributes));

    const QMap<QString, PersonTEI> l_saved = cm_list_person;
    cm_list_person.clear();
    QXmlStreamReader l_reader("<listPerson>" + l_xml + "</listPerson>");
    try{
        if(l_reader.readNextStartElement() && l_reader.name() == QString("listPerson")) readListPerson(l_reader);
    }
    catch(const M1Env::M1Exception& l_e){
        p_error = QString("invalid <person> element: %1").arg(l_e.message());
    }
    if(p_error.isEmpty() && l_reader.hasError())
        p_error = QString("invalid <person> element: %1 (line %2)").arg(l_reader.errorString()).arg(l_reader.lineNumber());
    if(p_error.isEmpty()){
        if(!cm_list_person.contains(p_key)) p_error = "the <person> element has no <persName>";
        else p_person = cm_list_person.value(p_key);
    }
    cm_list_person = l_saved;
    return p_error.isEmpty();
}

/**
 * @brief Person node made from <person> data read by parsePersonTei(), as an import does it (see getPersonFromKey()): main name
 * fields, birth/death dates, NMTMK key, alternate names. If a Person with this key already exists, it is completed (never
 * overwritten) and returned
 * @param p_key key (NMTMK) of the person
 * @param p_person the person data (at least one <persName>)
 * @return the Person node
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::createPerson(const QString& p_key, const PersonTEI& p_person){
    cm_list_person.clear();
    cm_person_done.clear();
    cm_person_cache_loaded = false;
    cm_list_person[p_key] = p_person;
    M1Store::Item_lv2* l_person = getPersonFromKey(p_key);
    cm_list_person.clear();
    cm_person_done.clear();
    cm_person_by_key.clear();
    cm_person_cache_loaded = false;
    return l_person;
}

/**
 * @brief The existing organization node having this key (NMTMK), shared by the lexicon entries of all the works (nullptr if none)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::existingOrg(const QString& p_key){
    clearOrgData();
    loadOrgCache();
    M1Store::Item_lv2* l_ret = cm_org_by_key.value(p_key, nullptr);
    clearOrgData();
    return l_ret;
}

/**
 * @brief Reads a TEI <org> element, e.g. obtained from Gemini by the editor ("Add to Lexicon" on a new organization key).
 * Nothing is written (see createOrg())
 * @param p_key key of the organization (replaces the @xml:id of the element)
 * @param p_org_xml text containing the <org> element (anything around it is ignored)
 * @param p_org [out] the organization data
 * @param p_error [out] why the element could not be read
 * @return true if the element was read and has at least one <orgName>
 */
bool M1MidPlane::TEIInterface::parseOrgTei(const QString& p_key, const QString& p_org_xml, OrgTEI& p_org, QString& p_error){
    static const QRegularExpression ls_re_org(R"(<org\b[^>]*>.*</org\s*>)", QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch l_match = ls_re_org.match(p_org_xml);
    if(!l_match.hasMatch()){
        p_error = "no <org> element found in the answer";
        return false;
    }
    QXmlStreamReader l_reader(l_match.captured(0));
    if(l_reader.readNextStartElement()) p_org = readOrg(l_reader);
    if(l_reader.hasError()) p_error = QString("invalid <org> element: %1 (line %2)").arg(l_reader.errorString()).arg(l_reader.lineNumber());
    else if(p_org.m_names.isEmpty()) p_error = "the <org> element has no <orgName>";
    p_org.m_key = p_key;
    return p_error.isEmpty();
}

/**
 * @brief Organization node made from data read by parseOrgTei(), as an import does it (see orgNode())
 * @param p_key key (NMTMK) of the organization
 * @param p_org the data (at least one name)
 * @return the node (an existing one having this key is completed, never overwritten)
 */
M1Store::Item_lv2* M1MidPlane::TEIInterface::createOrg(const QString& p_key, const OrgTEI& p_org){
    clearOrgData();
    OrgTEI l_data = p_org;
    l_data.m_key = p_key;
    M1Store::Item_lv2* l_org = orgNode(l_data, nullptr);
    clearOrgData();
    return l_org;
}

/**
 * @brief Label of a lexicon entry with no Person or organization: prefix + the longest text found so far in its occurrences
 * @param p_entry the entry (nothing done for person and organization entries)
 * @param p_text text of the current occurrence
 */
void M1MidPlane::TEIInterface::updateLexiconLabel(M1Store::Item_lv2* p_entry, const QString& p_text){
    // append mode: the known entries belong to other texts, they are left as they are
    if(cm_append_root != nullptr || isPersonEntry(p_entry) || isOrgEntry(p_entry)) return;
    QString l_text = p_text.simplified();
    QString l_label = QString(p_entry->text());
    QString l_prefix = l_label.left(l_label.indexOf(']') + 1);
    if(l_text.length() > l_label.mid(l_prefix.length()).trimmed().length())
        p_entry->setText_lv1(QString("%1 %2").arg(l_prefix).arg(l_text));
}

/**
 * @brief Lexicon definitions: <div type="lexicon"> (the reader is on its start tag, and is left on its end tag)
 *
 * Each <entry> is matched to the lexicon entry (LEXEY) of the current work having its @xml:id as key. Each of its <sense>
 * becomes a sense node (LXSNS) owned by the lexicon entry, right below its auto edge (in document order): label = text of the <sense>, TEINA field
 * = its @n, TEXID field = p_source_xml_id. <entry> @n/@type, <form>, <xr> and <head> are ignored. Entries with no lexicon entry are skipped (warned by preScan())
 */
void M1MidPlane::TEIInterface::loadLexiconDiv(QXmlStreamReader& p_reader, const QString& p_source_xml_id){
    int l_depth = 1; // nested <div> (category divs)
    M1Store::Item_lv2* l_entry = nullptr;
    // OWNS edge of the last sense created for the current entry (nullptr --> next one goes right below the auto edge)
    M1Store::Item_lv2* l_last_sense_edge = nullptr;
    int l_sense_count = 0;
    while(!p_reader.atEnd()){
        QXmlStreamReader::TokenType l_tt = p_reader.readNext();
        QStringView l_tag = p_reader.name();
        if(l_tt == QXmlStreamReader::EndElement && l_tag == QString("div")){
            if(--l_depth == 0) break;
        }
        else if(l_tt != QXmlStreamReader::StartElement) continue;
        else if(l_tag == QString("div")) l_depth++;
        else if(l_tag == QString("entry")){
            l_entry = cm_lex_entries.value(p_reader.attributes().value("xml:id").toString().trimmed(), nullptr);
            l_last_sense_edge = nullptr;
        }
        else if(l_tag == QString("sense")){
            QString l_n = p_reader.attributes().value("n").toString().trimmed();
            QString l_text = p_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            if(l_entry == nullptr) continue;
            M1Store::Item_lv2* l_sense = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_text.toUtf8().constData());
            l_sense->setType(M1Env::LEXICON_SENSE_SIID);
            if(l_n.length() > 0) l_sense->setFieldEdge(l_n, M1Env::TEI_N_ATTR_SIID);
            // provenance (@xml:id of the file title): duplicate import check of lexicon-only files, see preScan()
            if(p_source_xml_id.length() > 0) l_sense->setFieldEdge(p_source_xml_id, M1Env::TEI_XMLID_ATTR_SIID);
            // senses at the top of the entry, in document order: first one right below the auto edge, the others below the previous one
            l_last_sense_edge = l_last_sense_edge == nullptr ?
                l_entry->linkTo(l_sense, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_auto, M1Store::InsertionPoint::at_bottom) :
                l_entry->linkTo(l_sense, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_specified, M1Store::InsertionPoint::at_bottom, l_last_sense_edge);
            l_sense_count++;
        }
        // <head>, <form>, <xr> ignored
        else p_reader.skipCurrentElement();
    }
    qCDebug(g_cat_tei).noquote() << QString("<div type=\"lexicon\">: %1 sense(s) created").arg(l_sense_count);
}

/**@}*/ //end of TEILexicon
