#include <QXmlStreamReader>
#include <QElapsedTimer>
#include <QRegularExpression>

// #include <iostream>

#include "m1C_tei_interface.h"
#include "m1A_env.h"
#include "m1A_constants.h"
#include "m1B_graph_init.h"
// #include "m1B_lv2_item.h"
// #include "m1B_lv2_iterators.h"

// g_cat_tei
Q_LOGGING_CATEGORY(g_cat_tei, "tei_interface")

// inline elements that can take opening bracket(s) glued to them in the source ("(<bibl>") in their PCTLF field
// (see the Characters branch of loadTeiInternal()). Anything else (block elements, <note>, <l>, ...) leaves the
// bracket(s) as a Characters chunk of their own
static const QSet<QString> g_opener_taking_tags = {
    "hi", "foreign", "span", "formula", "code", "q", "name", "term", "title", "bibl",
    "publisher", "date", "pubPlace", "citedRange", "biblScope", "ref", "author"
};

// inline elements imported like <hi> (see loadTeiInternal())
static const QSet<QString> g_hi_like_tags = {"hi", "foreign", "span", "formula", "code"};

void M1MidPlane::TEIInterface::init(){}
void M1MidPlane::TEIInterface::loadTei1(const QString& p_file_path){
    if(QFile::exists(p_file_path)){
        loadTeiInternal1(p_file_path);
    }
    else qCDebug(g_cat_tei) << p_file_path << " does not exist";
}
void M1MidPlane::TEIInterface::loadTeiGeneric(const QString& p_file_path){
    if(QFile::exists(p_file_path)){
        loadTeiInternal(p_file_path);
    }
    else throw M1Env::M1Exception(QString("%1 does not exist").arg(p_file_path), 1044);
}

/**
 * @brief Imports the body of a TEI file under an existing text, in append mode (used for the cycles of AI chats)
 *
 * The <div>s of the <body> are added at the bottom of p_text_root, as loadTeiGeneric() would add them under a new text.
 * The header is not used: no text or work is created, and no lexicon entry either. The only keys a <name> or <term> may
 * hold are those of p_known_entries: each occurrence is linked to its entry (OCCLX/OCCLY), the entry itself is left as it
 * is (label, language). Any other key makes preScan() fail. The text identity check of preScan() is skipped. On failure
 * (M1Exception), errors() holds the problems found and nothing has been written (preScan() runs first).
 * Call it inside a Transaction.
 * @param p_file_path the TEI file (a minimal header is enough)
 * @param p_text_root the existing text receiving the body
 * @param p_known_entries existing lexicon entries (of any work) the keys may refer to, by key
 */
void M1MidPlane::TEIInterface::appendToText(const QString& p_file_path, M1Store::Item_lv2* p_text_root,
                                            const QMap<QString, M1Store::Item_lv2*>& p_known_entries){
    if(!QFile::exists(p_file_path)) throw M1Env::M1Exception(QString("%1 does not exist").arg(p_file_path), 1044);
    cm_append_root = p_text_root;
    cm_append_entries = p_known_entries;
    try{
        loadTeiInternal(p_file_path);
    }
    catch(...){
        cm_append_root = nullptr;
        cm_append_entries.clear();
        throw;
    }
    cm_append_root = nullptr;
    cm_append_entries.clear();
}

/**
 * @brief M1MidPlane::TEIInterface::loadTeiInternal1
 *
 * Slokas (BG)
 *
 * @param p_full_load
 */
void M1MidPlane::TEIInterface::loadTeiInternal1(const QString& p_file_path, bool p_validate_only){
    // QXmlStreamReader l_xml;
    QFile l_fin_tei(p_file_path);
    qCDebug(g_cat_tei) << "Exists: " << l_fin_tei.exists();

    // std::cout << "msg";
    // std::cout << "msg" << QString("Loading File %1").arg(p_file_path).toUtf8().constData();
    printf("%s\n", QString("Loading File %1").arg(p_file_path).toUtf8().constData());

    // the xml stream parse
    if (!l_fin_tei.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Failed to open file for reading:" << l_fin_tei.errorString();
        std::_Exit(0);
    }
    QXmlStreamReader l_xml_reader(&l_fin_tei);
    QString l_title;
    QString l_sub_title;
    QString l_alt_title;
    QString l_author_main;
    cm_cur_chapter_number = 0;
    cm_cur_sloka_number = 0;
    cm_indent = "";
    int l_indent_count = 4;

    bool l_found_title = false;
    bool l_found_author = false;
    bool l_found_at_least_one_chapter = false;
    bool l_found_at_least_one_sloka = false;
    bool l_found_sk = false;
    bool l_found_trnsl = false;
    bool l_found_wfw = false;
    bool l_found_translations = false;
    bool l_found_commentaries = false;

    while (!l_xml_reader.atEnd()) {
        QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
        QStringView l_tok_name = l_xml_reader.name();
        qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

        // text title(s)
        if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "title"){
            QXmlStreamAttributes l_att_1 = l_xml_reader.attributes();
            QString l_type = l_att_1.value("type").toString();

            QXmlStreamReader::TokenType l_tt_title = l_xml_reader.readNext();
            if(l_tt_title != QXmlStreamReader::Characters) throw M1Env::M1Exception("<title> not followed by Characters", 1000);
            QString l_title_text = l_xml_reader.text().toString().trimmed();
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<title type=\"%1\"> [%2]").arg(l_type).arg(l_title_text);

            if(l_type == "main") {
                l_title = l_title_text;
                l_found_title  = true;
            }
            else if(l_type == "sub") l_sub_title = l_title_text;
            else if(l_type == "alt") l_alt_title = l_title_text;

            // qCDebug(g_cat_tei).noquote() << l_title << l_sub_title << l_alt_title;
        }
        // text author(s): 1 main + any number of secondaries
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "author"){
            l_found_author = true;
            QXmlStreamReader::TokenType l_tt_author = l_xml_reader.readNext();
            if(l_tt_author != QXmlStreamReader::Characters) throw M1Env::M1Exception("<author> not followed by Characters", 1001);
            l_author_main = l_xml_reader.text().toString().trimmed();
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<author> main : %1").arg(l_author_main);

            cm_indent += QString(" ").repeated(l_indent_count);

            while (!l_xml_reader.atEnd()) {
                QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                QStringView l_tok_name = l_xml_reader.name();
                qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

                if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "persName"){
                    QXmlStreamReader::TokenType l_tt_name = l_xml_reader.readNext();
                    if(l_tt_name != QXmlStreamReader::Characters) throw M1Env::M1Exception("<persName> not followed by Characters", 1002);
                    QString l_author_name = l_xml_reader.text().toString().trimmed();

                    QXmlStreamReader::TokenType l_tt_role_1 = l_xml_reader.readNext();
                    if(l_tt_role_1 != QXmlStreamReader::StartElement || l_xml_reader.name() != "roleName") throw M1Env::M1Exception("<roleName> not found", 1003);
                    QXmlStreamReader::TokenType l_tt_role_2 = l_xml_reader.readNext();
                    if(l_tt_role_2 != QXmlStreamReader::Characters) throw M1Env::M1Exception("<roleName> not followed by Characters", 1004);
                    QString l_author_role = l_xml_reader.text().toString().trimmed();

                    cm_author_list.append(AuthorTEI(l_author_name, l_author_role));
                    qCDebug(g_cat_tei).noquote() << cm_indent << QString("<persName> 2ndary author : %1/%2").arg(l_author_name).arg(l_author_role);
                }
                else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "author"){
                    qCDebug(g_cat_tei).noquote() << cm_indent << QString("<author/> %1 (%2) [%3] author: %4")
                    .arg(l_title)
                        .arg(l_alt_title)
                        .arg(l_sub_title)
                        .arg(l_author_main);
                    break; // from <author> inner while
                }
            }
        }
        // end of TEI header
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "teiHeader"){
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<teiHeader/> %1 (%2) [%3] author: %4")
            .arg(l_title)
                .arg(l_alt_title)
                .arg(l_sub_title)
                .arg(l_author_main);

            // + m_author_list as built above
            // with lexicon --> p_with_lexicon = true
            create_text(l_title, l_alt_title, l_sub_title, l_author_main, true);
        }
        // lexicon or chapter start
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div1"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            if(l_type == "chapter"){
                // chapter start
                cm_cur_chapter_number = l_xml_reader.attributes().value("n").toInt();
                l_found_at_least_one_chapter = true;
                l_found_at_least_one_sloka = false;
                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div1 type=%1> Chapter %2 start").arg(l_type).arg(cm_cur_chapter_number);

                M1MidPlane::TEIInterface::cm_cur_chapter_vertex = M1Store::Item_lv2::getNew(
                    // vertex flags
                    M1Env::FULL_VERTEX,
                    // label
                    QString("Chapter %1").arg(cm_cur_chapter_number));
                cm_cur_chapter_vertex->setType(M1Env::TEXT_CHAPTER_SIID); //
                cm_cur_chapter_vertex->setFieldEdge(QString("%1").arg(cm_cur_chapter_number), M1Env::TEXT_CHAP_NUMBER_SIID);
                cm_text_root->linkTo(cm_cur_chapter_vertex, M1Store::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            }
            else if(l_type == "lexicon"){
                // lexicon start
                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div1 type=%1> Lexicon start").arg(l_type).arg(cm_cur_chapter_number);
                cm_indent += QString(" ").repeated(l_indent_count);

                bool l_found_one_entry = false;

                QString l_pos_text;
                QString l_lemma_text;
                QString l_url_dict_list;

                QList<FormLexicon> l_form_list;

                while (!l_xml_reader.atEnd()) {
                    QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                    QStringView l_tok_name = l_xml_reader.name();
                    qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

                    // start of entry
                    if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "entryFree"){
                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("<entryFree> start of one lexicon lemma entry").arg(l_type).arg(cm_cur_chapter_number);
                        cm_indent += QString(" ").repeated(l_indent_count);
                        l_pos_text = "";
                        l_lemma_text = "";
                        l_url_dict_list = "";
                        l_form_list.clear();
                    }
                    // end of lexicon entry (</entryFree>)
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "entryFree"){
                        if(l_pos_text.length() == 0) throw M1Env::M1Exception("no POS", 1005);
                        if(l_lemma_text.length() == 0) throw M1Env::M1Exception("no lemma text", 1006);
                        // if(l_url_dict_list.length() == 0) throw M1Env::M1Exception("no dictionary reference", 1004);
                        if(l_form_list.length() == 0) throw M1Env::M1Exception("no inflected forms", 1007);

                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "<entryFree/> End of lexicon entry";
                        qCDebug(g_cat_tmp_spotlight).noquote() << cm_indent << QString("lemma: %1 POS: %2 Dictionary ref: %3").arg(l_lemma_text).arg(l_pos_text).arg(l_url_dict_list);
                        for(const FormLexicon& f: l_form_list)
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("    form: %1 Grammar: %2").arg(f.form()).arg(f.grammar());
                        l_found_one_entry = true;

                        create_Lexicon_Entry(l_lemma_text, l_pos_text, l_url_dict_list, l_form_list);
                    }
                    // POS
                    else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "pos"){
                        QXmlStreamReader::TokenType l_tt_sk = l_xml_reader.readNext();
                        if(l_tt_sk != QXmlStreamReader::Characters) throw M1Env::M1Exception("<pos> not followed by Characters", 1008);
                        l_pos_text = l_xml_reader.text().toString().trimmed();

                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("<pos> value: %1").arg(l_pos_text);
                    }
                    // form: lemma or inflected
                    else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "form"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        // provisional reading of attribute corresp (only present if type=lemma)
                        QString l_url_dict_list_tmp = l_xml_reader.attributes().value("corresp").toString();

                        // common element: <orth>
                        l_tt = l_xml_reader.readNext();
                        if(!(l_tt == QXmlStreamReader::StartElement && l_xml_reader.name() == "orth"))
                            throw M1Env::M1Exception("<form> not followed by <orth>", 1009);

                        QXmlStreamReader::TokenType l_tt_or = l_xml_reader.readNext();
                        if(l_tt_or != QXmlStreamReader::Characters) throw M1Env::M1Exception("<orth> not followed by Characters", 1010);
                        QString l_orth_text = l_xml_reader.text().toString().trimmed();

                        l_tt_or = l_xml_reader.readNext();
                        if(!(l_tt_or == QXmlStreamReader::EndElement && l_xml_reader.name() == "orth"))
                            throw M1Env::M1Exception("<orth> not closed", 1011);

                        if(l_type == "lemma"){
                            // lemma
                            l_lemma_text = l_orth_text;
                            l_url_dict_list = l_url_dict_list_tmp;

                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<form type=%1 url=%2> orth: %3").arg(l_type).arg(l_url_dict_list).arg(l_orth_text);
                        }
                        else if(l_type == "inflected"){
                            // inflected
                            QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                            if(!(l_tt == QXmlStreamReader::StartElement && l_xml_reader.name() == "gram"))
                                throw M1Env::M1Exception("inflected <form> does not contain <gram>", 1012);

                            QXmlStreamReader::TokenType l_tt_gr = l_xml_reader.readNext();
                            if(l_tt_gr != QXmlStreamReader::Characters) throw M1Env::M1Exception("<gram> not followed by Characters", 1013);
                            QString l_gram_text = l_xml_reader.text().toString().trimmed();

                            l_form_list.append(FormLexicon(l_orth_text, l_gram_text));

                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<form type=%1> gram: %2 orth: %3").arg(l_type).arg(l_gram_text).arg(l_orth_text);
                        }
                    }
                    // end of lexicon section (</div1>)
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div1"){
                        cm_indent.chop(l_indent_count);
                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "<div1/> End of lexicon";
                        if(! l_found_one_entry) throw M1Env::M1Exception("Lexicon has 0 entries", 1014);
                        break;
                    }
                }
            }
        }
        // sloka start
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div2"){
            l_found_sk = false;
            l_found_trnsl = false;
            l_found_wfw = false;
            l_found_translations = false;
            l_found_commentaries = false;

            QString l_type = l_xml_reader.attributes().value("type").toString();
            cm_cur_sloka_number = l_xml_reader.attributes().value("n").toInt();
            l_found_at_least_one_sloka = true;
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div2 type=%1> Sloka %2.%3 start").arg(l_type).arg(cm_cur_chapter_number).arg(cm_cur_sloka_number);
            // std::cout << QString("Loading Sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).toUtf8().constData();
            printf("%s\n", QString("Loading Sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).toUtf8().constData());

            cm_cur_sloka_vertex = M1Store::Item_lv2::getNew(
                // vertex flags
                M1Env::FULL_VERTEX,
                // label
                QString("Sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number)); // TEXT_SLOKA_NUMBER_SIID
            cm_cur_sloka_vertex->setType(M1Env::SLOKA_SIID);
            cm_cur_sloka_vertex->setFieldEdge(QString("%1").arg(cm_cur_sloka_number), M1Env::TEXT_SLOKA_NUMBER_SIID);
            cm_cur_chapter_vertex->linkTo(cm_cur_sloka_vertex, M1Store::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        }
        // sloka sk text
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "l"){
            l_found_sk = true;
            QXmlStreamReader::TokenType l_tt_sk = l_xml_reader.readNext();
            if(l_tt_sk != QXmlStreamReader::Characters) throw M1Env::M1Exception("<l> not followed by Characters", 1015);
            QString l_sloka_text1 = l_xml_reader.text().toString().trimmed();
            QXmlStreamReader::TokenType l_tt_caesura = l_xml_reader.readNext();
            if(l_tt_caesura != QXmlStreamReader::StartElement && l_xml_reader.name() != "caesura") throw M1Env::M1Exception("No caesura in Sloka", 1016);
            l_xml_reader.readNext(); // to pass the automatic EndElement after <caesura/>
            QXmlStreamReader::TokenType l_tt_sk2 = l_xml_reader.readNext();
            if(l_tt_sk2 != QXmlStreamReader::Characters) qFatal() << QString("No Characters after caesura: %1").arg(l_tt_sk2);
            QString l_sloka_text2 = l_xml_reader.text().toString().trimmed();
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("Sloka %1.%2: %3")
                                                             .arg(cm_cur_chapter_number)
                                                             .arg(cm_cur_sloka_number)
                                                             .arg(QString("%1 । %2").arg(l_sloka_text1).arg(l_sloka_text2));

            M1Store::Item_lv2* l_sloka_line = M1Store::Item_lv2::getNew(
                // vertex flags
                M1Env::FULL_VERTEX,
                // label
                QString("%1 । %2").arg(l_sloka_text1).arg(l_sloka_text2));
            l_sloka_line->setType(M1Env::TEXT_SLOKA_LINE_SIID);
            cm_cur_sloka_vertex->linkTo(l_sloka_line, M1Store::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        }
        // sloka transliteration
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "seg"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            if(l_type == "transliteration"){
                l_found_trnsl = true;
                QString l_standard = l_xml_reader.attributes().value("standard").toString();
                QXmlStreamReader::TokenType l_tt_trl = l_xml_reader.readNext();
                if(l_tt_trl != QXmlStreamReader::Characters) throw M1Env::M1Exception("<seg type=transliteration> not followed by Characters", 1017);
                QString l_trl_text = l_xml_reader.text().toString().trimmed();
                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<seg type=\"%1\" standard=\"%2\"> %3").arg(l_type).arg(l_standard).arg(l_trl_text);

                M1Store::Item_lv2* l_sloka_transl = M1Store::Item_lv2::getNew(
                    // vertex flags
                    M1Env::FULL_VERTEX,
                    // label
                    l_trl_text);
                l_sloka_transl->setType(M1Env::TEXT_SLOKA_TRANSLIT_SIID);
                cm_cur_sloka_vertex->linkTo(l_sloka_transl, M1Store::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            }
        }
        // div3 start (wfw, translation or commentaries block)
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div3"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_sub_type = l_xml_reader.attributes().value("subtype").toString();

            // word-for-word block
            if(l_type == "wfw-block" && l_sub_type == "empty"){
                // skip wfw block (while marking it as being there) if indicated as empty
                l_found_wfw = true;
            }
            else if(l_type == "wfw-block"){
                l_found_wfw = true;

                QString l_sk_segment;
                QString l_transliteration;
                QString l_translation;

                bool l_is_first = true;

                QList<Form_WfW> l_form_list;

                bool l_found_one_wfw = false;
                bool l_found_wfw_translation = false;
                bool l_found_wfw_transliteration = false;
                bool l_found_wfw_morphology = false;

                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div3> start of wfw block for sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number);
                int l_cur_word = 1;
                cm_indent += QString(" ").repeated(l_indent_count);

                while (!l_xml_reader.atEnd()) {
                    QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                    QStringView l_tok_name = l_xml_reader.name();
                    qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

                    // wfw-unit <seg>
                    if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "seg"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        if(l_type == "wfw-unit"){
                            l_found_one_wfw = true;
                            l_found_wfw_translation = false;
                            l_found_wfw_transliteration = false;
                            l_found_wfw_morphology = false;

                            QXmlStreamReader::TokenType l_tt_wfw = l_xml_reader.readNext();
                            if(l_tt_wfw != QXmlStreamReader::Characters) throw M1Env::M1Exception("<seg type=transliteration> not followed by Characters", 1018);
                            QString l_wfw_form = l_xml_reader.text().toString().trimmed();
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("Word Word %1.%2.%3 <seg type=\"%4\"> %5")
                                                                             .arg(cm_cur_chapter_number)
                                                                             .arg(cm_cur_sloka_number)
                                                                             .arg(l_cur_word)
                                                                             .arg(l_type)
                                                                             .arg(l_wfw_form);
                            l_sk_segment = l_wfw_form;
                        }
                    }
                    // <interp> --> wfw transliteration/wfw translation/one wfw morphology line inside interpGrp
                    else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "interp"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        // wfw transliteration
                        if(l_type == "transliteration"){
                            l_found_wfw_transliteration = true;
                            QString l_source = l_xml_reader.attributes().value("source").toString();
                            QString l_standard = l_xml_reader.attributes().value("standard").toString();
                            QXmlStreamReader::TokenType l_tt_interp = l_xml_reader.readNext();
                            if(l_tt_interp == QXmlStreamReader::Characters){
                                QString l_trl_text = l_xml_reader.text().toString().trimmed();
                                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<interp type=\"%1\" source=\"%2\" standard=\"%3\"> %4").arg(l_type).arg(l_source).arg(l_standard).arg(l_trl_text);
                                l_transliteration = l_trl_text;
                            }
                        }
                        // wfw translation
                        else if(l_type == "translation"){
                            l_found_wfw_translation = true;
                            QString l_source = l_xml_reader.attributes().value("source").toString();
                            QXmlStreamReader::TokenType l_tt_interp = l_xml_reader.readNext();
                            if(l_tt_interp != QXmlStreamReader::Characters) throw M1Env::M1Exception("<interp type=translation> not followed by Characters", 1019);
                            QString l_trl_text = l_xml_reader.text().toString().trimmed();
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<interp type=\"%1\" source=\"%2\"> %3").arg(l_type).arg(l_source).arg(l_trl_text);
                            l_translation = l_trl_text;
                        }
                        // one wfw morphology line inside interpGrp
                        else if(l_type == "morphology"){
                            QString l_lemma = l_xml_reader.attributes().value("lemma").toString();
                            QString l_pos = l_xml_reader.attributes().value("pos").toString();
                            QString l_ref = l_xml_reader.attributes().value("lemmaRef").toString();
                            QString l_grv = l_xml_reader.attributes().value("msd").toString();

                            QXmlStreamReader::TokenType l_tt_interp = l_xml_reader.readNext();
                            if(l_tt_interp != QXmlStreamReader::Characters) throw M1Env::M1Exception("<interp type=morphology> not followed by Characters", 1020);

                            QString l_form_text = l_xml_reader.text().toString().trimmed();
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<interp type=\"%1\" lemma=\"%2\" pos=\"%3\" msg=\"%4\" lemmaRef=\"%5\"> %6")
                                                                             .arg(l_type).arg(l_lemma).arg(l_pos).arg(l_grv).arg(l_ref).arg(l_form_text);

                            l_form_list.append(Form_WfW(l_form_text, l_lemma, l_pos, l_ref, l_grv));
                        }
                    }
                    // start wfw morphology (<interpGrp>)
                    else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "interpGrp"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        if(l_type == "morphology"){
                            l_found_wfw_morphology = true;
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<interpGrp> start of INRIA morphology block for sloka %1.%2 word %3")
                                                                             .arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).arg(l_cur_word);
                            cm_indent += QString(" ").repeated(l_indent_count);
                        }
                    }
                    // end of wfw morphology (</interpGrp>)
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "interpGrp"){
                        l_cur_word += 1;
                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "<interpGrp/> End of INRIA morphology block";
                    }
                    // end of wfw unit </seg>
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "seg"){
                        if(! l_found_wfw_translation) throw M1Env::M1Exception(QString("Word %1.%2.%3 has no wfw translation")
                                                         .arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).arg(l_cur_word), 1021);
                        if(! l_found_wfw_transliteration) throw M1Env::M1Exception(QString("Word %1.%2.%3 has no wfw transliteration")
                                                         .arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).arg(l_cur_word), 1022);
                        if(! l_found_wfw_morphology) throw M1Env::M1Exception(QString("Word %1.%2.%3 has no wfw morphology group")
                                                         .arg(cm_cur_chapter_number).arg(cm_cur_sloka_number).arg(l_cur_word), 1023);

                        qCDebug(g_cat_tei).noquote() << cm_indent << "<seg/> End of wfw group";
                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("WfW segment: %1 Translit: %2 Translat: %3")
                                                                                   .arg(l_sk_segment)
                                                                                   .arg(l_transliteration)
                                                                                   .arg(l_translation);
                        for(const Form_WfW& f: l_form_list)
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("    %1").arg(f.dbgOneLiner());

                        create_wfw_unit(l_sk_segment, l_transliteration, l_translation, l_form_list, l_is_first);
                        l_is_first = false;

                        l_form_list.clear();
                    }
                    // end of wfw block <div3>
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div3"){
                        if(! l_found_one_wfw) throw M1Env::M1Exception(QString("SLoka %1.%2 has has no wfw units")
                                                         .arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1024);

                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "End of wfw block";
                        break; // from the inner wfw while
                    }
                    l_cur_word += 1;
                } // end of wfw while
            }
            // translations block
            else if(l_type == "translations-block"){
                l_found_translations = true;
                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div3> start of translation block for sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number);
                cm_indent += QString(" ").repeated(l_indent_count);

                QString l_source_txt;
                QString l_language;
                AuthorTEI l_main_author;

                bool l_is_first = true;

                while (!l_xml_reader.atEnd()) {
                    QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                    QStringView l_tok_name = l_xml_reader.name();
                    qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

                    if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div4"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        l_language = l_xml_reader.attributes().value("xml:lang").toString();
                        if(l_type == "translation"){
                            l_source_txt = l_xml_reader.attributes().value("source").toString();
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div4 type=\"%1\">").arg(l_type);
                        }
                    }
                    else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "author"){
                        l_main_author = readPersName(l_xml_reader);
                        if(l_main_author.isEmpty()) throw M1Env::M1Exception("No main author", 1025);

                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("<persName> translation author : %1/%2").arg(l_main_author.name()).arg(l_main_author.role());
                    }
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "author"){
                        QString l_translation_text = skipUntil(l_indent_count, cm_indent, l_xml_reader, "div4");
                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("translation (%1/%2) [%3]:")
                                                                         .arg(l_source_txt).arg(l_main_author.name()).arg(l_translation_text.length()) << l_translation_text;

                        addTranslationBhashya(l_translation_text, l_language, l_source_txt, l_main_author, AuthorTEI(), true, l_is_first);
                        l_is_first = false;
                    }
                    else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div3"){
                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "End of translation block";
                        break; // from the inner translation while
                    }
                } // end of translation while
            }
            // commentaries block
            else if(l_type == "commentaries-block"){
                l_found_commentaries = true;
                qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div3> start of commentaries block for sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number);
                cm_indent += QString(" ").repeated(l_indent_count);

                QString l_source_txt;
                QString l_language;
                AuthorTEI l_main_author;
                AuthorTEI l_secondary_author;

                bool l_is_first = true;

                while (!l_xml_reader.atEnd()) {
                    if(! cm_no_read){ // because readPersName() may read a token ahead
                        cm_tt = l_xml_reader.readNext();
                        Q_ASSERT_X(!l_xml_reader.hasError(),
                                   "TEI read, Sloka comment section",
                                   QString("l_xml_reader.error(): %1").arg(l_xml_reader.error()).toUtf8().constData());
                    }
                    cm_no_read = false;
                    QStringView l_tok_name = l_xml_reader.name();
                    qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tt << l_xml_reader.name();

                    if(cm_tt == QXmlStreamReader::StartElement && l_tok_name == "div4"){
                        QString l_type = l_xml_reader.attributes().value("type").toString();
                        l_language = l_xml_reader.attributes().value("xml:lang").toString();
                        if(l_type == "commentary"){
                            l_source_txt = l_xml_reader.attributes().value("source").toString();
                            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div4 type=\"%1\">").arg(l_type);
                        }
                    }
                    else if(cm_tt == QXmlStreamReader::StartElement && l_tok_name == "author"){
                        l_main_author = readPersName(l_xml_reader);
                        l_secondary_author = readPersName(l_xml_reader);
                        if(l_main_author.isEmpty()) throw M1Env::M1Exception("No main author", 1026);
                    }
                    else if(cm_tt == QXmlStreamReader::EndElement && l_tok_name == "author"){
                        qCDebug(g_cat_tei).noquote() << "Main Author:" << l_main_author.name() << l_main_author.role()
                                                               << "Main Author:" << l_secondary_author.name() << l_secondary_author.role()
                                                               << l_language << l_xml_reader.name();
                        QString l_commentary_text = skipUntil(l_indent_count, cm_indent, l_xml_reader, "div4");
                        if(l_xml_reader.hasError())
                            qCDebug(g_cat_tei).noquote() << "XML parsing ERROR" << l_xml_reader.error() << l_xml_reader.errorString();
                        qCDebug(g_cat_tei).noquote() << cm_indent << QString("commentary (%1/%2) [%3]:")
                                                                         .arg(l_source_txt).arg(l_main_author.name()).arg(l_commentary_text.length()) << l_commentary_text;

                        addTranslationBhashya(l_commentary_text, l_language, l_source_txt, l_main_author, l_secondary_author, false, l_is_first);
                        l_is_first = false;
                    }
                    else if(cm_tt == QXmlStreamReader::EndElement && l_tok_name == "div3"){
                        cm_indent.chop(l_indent_count);
                        qCDebug(g_cat_tei).noquote() << cm_indent << "End of commentaries block";
                        break; // from the inner commentaries while
                    }
                } // end of commentaries while
            } // end of <div3> (wfw or commentaries or translations blocks)
        }
        // chapter end
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div1"){
            if(! l_found_at_least_one_sloka) throw M1Env::M1Exception(QString("Chapter %1 has 0 Sloka").arg(cm_cur_chapter_number), 1027);
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("End of chapter %1").arg(cm_cur_chapter_number);
        }
        // Sloka end
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div2"){
            if(! l_found_sk) throw M1Env::M1Exception(QString("Sloka %1.%2 has no sanskrit text").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1028);
            if(! l_found_trnsl) throw M1Env::M1Exception(QString("Sloka %1.%2 has no transliteration text").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1029);
            if(! l_found_wfw) throw M1Env::M1Exception(QString("Sloka %1.%2 has no wfw section").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1030);
            if(! l_found_translations) throw M1Env::M1Exception(QString("Sloka %1.%2 has no translations section").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1031);
            if(! l_found_commentaries) throw M1Env::M1Exception(QString("Sloka %1.%2 has no commentaries section").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number), 1032);

            qCDebug(g_cat_tei).noquote() << cm_indent << QString("End of Sloka %1.%2").arg(cm_cur_chapter_number).arg(cm_cur_sloka_number);

            // if(cm_cur_chapter_number == 1 && cm_cur_sloka_number == 10) break;
        }
    }

    // end of text
    if(! l_found_title) throw M1Env::M1Exception("No title", 1033);
    if(! l_found_author) throw M1Env::M1Exception("No author", 1034);
    if(! l_found_at_least_one_chapter) throw M1Env::M1Exception("No chapters", 1035);
}

/**
 * @brief Store the key of a <name>, <author> or <term> chunk in a NMTMK field
 *
 * The key is that of @ref (leading '#' removed): in the text, @xml:id is refused by preScan(). Nothing is stored if there is none.
 * @param p_chunk the chunk created for the element
 * @param p_xml_id value of @xml:id ("" if absent)
 * @param p_ref value of @ref ("" if absent)
 * @return the key ("" if none)
 */
QString M1MidPlane::TEIInterface::setNameTermKey(M1Store::Item_lv2* p_chunk, const QString& p_xml_id, const QString& p_ref){
    QString l_key = nameTermKey(p_xml_id, p_ref);
    if(l_key.length() > 0) p_chunk->setFieldEdge(l_key, M1Env::TEI_NAME_TERM_KEY_SIID);
    return l_key;
}

/**
 * @brief M1MidPlane::TEIInterface::loadTeiInternal
 *
 * History textbook
 *
 * @param p_file_path
 * @param p_validate_only
 */
void M1MidPlane::TEIInterface::loadTeiInternal(const QString& p_file_path, bool p_validate_only){
    qCDebug(g_cat_tei).noquote() << "loadTeiGeneric() loading file:" << p_file_path;
    // state left by a previous import in the same session (possibly aborted, possibly rolled back: no stale Item pointers)
    cm_warnings.clear();
    cm_author_list.clear();
    cm_cache_tei_ent.clear();
    cm_tei_elements_stack = std::stack<TEIStackLevel>();
    cm_last_created = nullptr;
    cm_text_root = nullptr;
    cm_work = nullptr;
    cm_pending_work_authors.clear();
    cm_pending_text_authors.clear();
    // read-only checks + header lists (<listPerson>, other lists --> lexicon categories). Throws if the file cannot be imported
    QString l_text_xml_id = preScan(p_file_path);
    // quotation marks of the inline <quote>s (imported as <q>) to be stripped, by text run
    const QHash<qint64, int> l_quote_mark_runs = quoteMarkRuns(p_file_path);
    QFile l_fin_tei(p_file_path);
    qCDebug(g_cat_tei) << "Exists: " << l_fin_tei.exists();

    // the xml stream parse
    if (!l_fin_tei.open(QIODevice::ReadOnly | QIODevice::Text))
        throw M1Env::M1Exception(QString("Failed to open file for reading: %1").arg(l_fin_tei.errorString()), 1042);
    const qint64 l_file_size = std::max<qint64>(1, l_fin_tei.size());
    int l_progress_counter = 0;
    QXmlStreamReader l_xml_reader(&l_fin_tei);
    cm_indent = "";

    int l_indent_count = 4;
    int l_heading_number = 1;
    int l_hi_number = 1;
    int l_stanza_number = 1;
    int l_verse_number = 1;
    // running count of <note> elements since the beginning of the text, used as @n when it is missing
    int l_note_number = 1;
    cm_cur_paragraph_number = 1;

    // header <monogr>: the work this text belongs to
    QString l_work_title;
    QString l_work_subtitle;
    QString l_work_key;
    QList<std::pair<QString, QString>> l_work_authors;

    QString l_hi_rend;
    QString l_hi_type;
    QString l_note_type;
    QString l_note_place;
    QString l_note_n;

    QString l_title;
    QString l_sub_title;
    QString l_alt_title;
    QString l_author_main;
    // (name, key) of the authors of the text: the first <author>, then those with the role "Author"
    QList<std::pair<QString, QString>> l_text_authors;
    // cm_cur_chapter_number = 0;
    // cm_cur_sloka_number = 0;
    cm_indent = "";

    bool l_found_title = false;
    bool l_found_author = false;
    bool l_in_table = false;
    bool l_picture_path_pending = false;
    // bool l_found_at_least_one_chapter = false;
    // bool l_found_at_least_one_sloka = false;
    // bool l_found_sk = false;
    // bool l_found_trnsl = false;
    // bool l_found_wfw = false;
    // bool l_found_translations = false;
    // bool l_found_commentaries = false;

    // ---- <teiHeader> ----
    while (!l_xml_reader.atEnd()) {
        QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
        QStringView l_tok_name = l_xml_reader.name();

        if( !(l_tt == QXmlStreamReader::Characters && l_xml_reader.text().toString().trimmed().length() == 0))
            qCDebug(g_cat_tei).noquote() << cm_indent << format_tt_token(l_xml_reader);

        // work this text belongs to (title, author(s)) --> see linkTextToWork() below
        if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "monogr")
            readMonogr(l_xml_reader, l_work_title, l_work_subtitle, l_work_key, l_work_authors);
        // header lists (<listPerson>, <listPlace>, <list type="term">, ...) already read by preScan(). Skipped entirely so that
        // the <title>/<author> elements they contain are not mistaken for those of the text
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name.startsWith(QString("list")))
            l_xml_reader.skipCurrentElement();
        // text title(s)
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "title"){
            QString l_type = l_xml_reader.attributes().value("type").toString();

            QXmlStreamReader::TokenType l_tt_title = l_xml_reader.readNext();
            if(l_tt_title != QXmlStreamReader::Characters) throw M1Env::M1Exception("<title> not followed by Characters", 1036);
            QString l_title_text = l_xml_reader.text().toString().trimmed();
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<title type=\"%1\"> [%2]")
                                                             .arg(l_type)
                                                             .arg(M1Store::StorageStatic::maxLengthChop(l_title_text, 50));

            if(l_type == "main" || l_type == QString("") ){
                l_title = l_title_text;
                l_found_title  = true;
            }
            else if(l_type == "sub") l_sub_title = l_title_text;
            else if(l_type == "alt") l_alt_title = l_title_text;

            // qCDebug(g_cat_tei).noquote() << l_title << l_sub_title << l_alt_title;
        }
        // text author(s) list (main = first)
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "author"){
            l_found_author = true;
            const QString l_author_key = nameTermKey(l_xml_reader.attributes().value("xml:id").toString(), l_xml_reader.attributes().value("ref").toString());

            // QXmlStreamReader::TokenType l_tt_author = l_xml_reader.readNext();
            // if(l_tt_author != QXmlStreamReader::Characters) throw M1Env::M1Exception("<author> not followed by Characters", 1001);
            // l_author_main = l_xml_reader.text().toString().trimmed();
            // qCDebug(g_cat_tei).noquote() << cm_indent << QString("<author> main : %1").arg(l_author_main);

            cm_indent += QString(" ").repeated(l_indent_count);

            while (!l_xml_reader.atEnd()) {
                QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
                QStringView l_tok_name = l_xml_reader.name();

                if( !(l_tt == QXmlStreamReader::Characters && l_xml_reader.text().toString().trimmed().length() == 0))
                    qCDebug(g_cat_tei).noquote() << cm_indent << "Inner" << format_tt_token(l_xml_reader);

                if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "persName"){
                    QXmlStreamReader::TokenType l_tt_name = l_xml_reader.readNext();
                    if(l_tt_name != QXmlStreamReader::Characters) throw M1Env::M1Exception("<persName> not followed by Characters", 1037);
                    QString l_author_name = l_xml_reader.text().toString().trimmed();

                    if(l_author_main.length() == 0) l_author_main = l_author_name;

                    QXmlStreamReader::TokenType l_tt_role_1 = l_xml_reader.readNext();
                    if(l_tt_role_1 != QXmlStreamReader::StartElement || l_xml_reader.name() != "roleName") throw M1Env::M1Exception("<roleName> not found", 1038);
                    QXmlStreamReader::TokenType l_tt_role_2 = l_xml_reader.readNext();
                    if(l_tt_role_2 != QXmlStreamReader::Characters) throw M1Env::M1Exception("<roleName> not followed by Characters", 1039);
                    QString l_author_role = l_xml_reader.text().toString().trimmed();

                    cm_author_list.append(AuthorTEI(l_author_name, l_author_role));
                    if(l_author_name.length() > 0 && (l_text_authors.isEmpty() || l_author_role.compare("Author", Qt::CaseInsensitive) == 0))
                        l_text_authors.append({l_author_name, l_author_key});
                    qCDebug(g_cat_tei).noquote() << cm_indent << QString("<persName> author : %1 Role : %2").arg(l_author_name).arg(l_author_role);
                }
                else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "author"){
                    cm_indent.chop(l_indent_count);
                    qCDebug(g_cat_tei).noquote() << cm_indent << QString("<author/> %1%2%3 author: %4")
                        .arg(M1Store::StorageStatic::maxLengthChop(l_title, 40))
                        .arg(l_alt_title.length() > 0 ? " (" + l_alt_title + ")" : "")
                        .arg(l_sub_title.length() > 0 ? " [" + l_sub_title + "]" : "")
                        .arg(l_author_main);
                    break; // from <author> inner while
                }
            }
        }
        // end of TEI header, append mode (see appendToText()): the body goes under an existing text, no work, no lexicon
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "teiHeader" && cm_append_root != nullptr){
            cm_text_root = cm_append_root;
            cm_work = nullptr;
            loadLexicon(nullptr, false);
            break; // from <teiHeader> loop
        }
        // end of TEI header
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "teiHeader"){
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<teiHeader/> %1%2%3 author: %4")
                .arg(M1Store::StorageStatic::maxLengthChop(l_title, 30))
                .arg(l_alt_title.length() > 0 ? " (" + l_alt_title + ")" : "")
                .arg(l_sub_title.length() > 0 ? " [" + l_sub_title + "]" : "")
                .arg(l_author_main);

            // lexicon-only file (see preScan()): no text node, only the lexicon definitions of the work
            if(cm_lexicon_only){
                cm_text_root = nullptr;
                cm_work = findWork(l_work_title, l_work_key);
                loadLexicon(cm_work, true);
                while(!l_xml_reader.atEnd()){
                    QXmlStreamReader::TokenType l_tt_lx = l_xml_reader.readNext();
                    if(l_tt_lx != QXmlStreamReader::StartElement || l_xml_reader.name() != QString("div")) continue;
                    QString l_div_type = l_xml_reader.attributes().value("type").toString();
                    if(l_div_type == "lexicon") loadLexiconDiv(l_xml_reader, l_text_xml_id);
                    else if(l_div_type == "bibliography") l_xml_reader.skipCurrentElement(); // ignored for the moment
                }
                return;
            }
            // + m_author_list as built above
            create_text(l_title, l_alt_title, l_sub_title, "");
            for(const auto& l_author : std::as_const(l_text_authors))
                // once an author is pending, the next ones are as well: their order is kept
                if(!cm_pending_text_authors.isEmpty() || !linkTextAuthor(cm_text_root, l_author.first, l_author.second, false)) cm_pending_text_authors.append(l_author);
            // text identity (checked by preScan(): no text with this @xml:id in the graph)
            cm_text_root->setFieldEdge(l_text_xml_id, M1Env::TEI_XMLID_ATTR_SIID);
            cm_work = linkTextToWork(cm_text_root, l_work_title, l_work_subtitle, l_work_key, l_work_authors);
            // lexicon folders of the work (created if needed) and its existing entries
            loadLexicon(cm_work, true);
            break; // from <teiHeader> loop
        }
    }

    // ---- <text> ----
    // @xml:id / @ref of a <figure>, held until the <graphic> that creates the figure node
    QString l_figure_xml_id;
    QString l_figure_ref;
    while (!l_xml_reader.atEnd()) {
        QXmlStreamReader::TokenType l_tt = l_xml_reader.readNext();
        QStringView l_tok_name = l_xml_reader.name();
        if(cm_progress_callback && ++l_progress_counter % 500 == 0)
            cm_progress_callback(double(l_fin_tei.pos()) / double(l_file_size));

        // @xml:id / @ref of the current start tag, whatever the tag. Captured here because some branches
        // below consume the element (readElementText()). Stored at the end of the loop body on the node created
        // for the element (cm_last_created, set by the create_xxx() functions)
        QString l_start_tag;
        QString l_start_xml_id;
        QString l_start_ref;
        if(l_tt == QXmlStreamReader::StartElement){
            l_start_tag = l_tok_name.toString();
            l_start_xml_id = l_xml_reader.attributes().value("xml:id").toString().trimmed();
            l_start_ref = l_xml_reader.attributes().value("ref").toString().trimmed();
            cm_last_created = nullptr;
        }

        if( !(l_tt == QXmlStreamReader::Characters && l_xml_reader.text().toString().trimmed().length() == 0))
            qCDebug(g_cat_tei).noquote() << cm_indent << format_tt_token(l_xml_reader);

        // opening bracket(s) left pending by the previous Characters run (see below) and not followed by an
        // inline element that can take it in its PCTLF (end of the container, block element, <note>, ...):
        // restored as a Characters chunk of its own. A following Characters run takes it back itself
        if(!cm_tei_elements_stack.empty() && cm_tei_elements_stack.top().pendingOpener().length() > 0 &&
           (l_tt == QXmlStreamReader::EndElement ||
            (l_tt == QXmlStreamReader::StartElement && !g_opener_taking_tags.contains(l_tok_name.toString())))){
            QString l_opener = cm_tei_elements_stack.top().pendingOpener();
            cm_tei_elements_stack.top().setPendingOpener("");
            create_chunk(l_opener, "Characters");
        }

        if(l_picture_path_pending && l_tt == QXmlStreamReader::StartElement && !(l_tok_name == "graphic")) throw M1Env::M1Exception("<figure> not followed by <graphic>", 1040);
        // <div type="lexicon">: definitions of the lexicon entries of the work (consumed up to its </div>)
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div" && l_xml_reader.attributes().value("type") == QString("lexicon"))
            loadLexiconDiv(l_xml_reader, l_text_xml_id);
        // <div type="bibliography">: ignored for the moment
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div" && l_xml_reader.attributes().value("type") == QString("bibliography"))
            l_xml_reader.skipCurrentElement();
        // <div>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "div"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_div_n = l_xml_reader.attributes().value("n").toString();

            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Div, create_div(l_type, l_div_n)));
            // conversations: <div type="question"> / <div type="answer"> get a "Question:" / "Answer:" heading
            // (same structure as a <head> from the source: <head> chunk owning a Characters chunk)
            if(l_type == "question" || l_type == "answer"){
                // the @xml:id / @ref of the <div> start tag go to the <div>, not to its generated heading (see the end of the loop)
                M1Store::Item_lv2* l_div_node = cm_last_created;
                cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkHeading,
                                                         create_chunk(QString("Heading %1").arg(l_heading_number++), "head", "")));
                setNewGuid(cm_tei_elements_stack.top().item());
                create_chunk(l_type == "question" ? "Question:" : "Answer:", "Characters");
                cm_tei_elements_stack.pop();
                cm_last_created = l_div_node;
            }

            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<div type=%1 n=%2> start").arg(l_type).arg(l_div_n);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // front / back matter, title page, epigraph: <div>-like containers (TEXT_DIV whose TETAG field holds the tag,
        // see divLikeTags()), so that the exporter can write them back as such
        else if(l_tt == QXmlStreamReader::StartElement && divLikeTags().contains(l_tok_name.toString())){
            const QString l_tag = l_tok_name.toString();
            const QString l_type = l_xml_reader.attributes().value("type").toString();
            M1Store::Item_lv2* l_div = create_div(l_type, "");
            l_div->setText_lv1(l_type.isEmpty() ? QString("<%1>").arg(l_tag) : QString("<%1 type=%2>").arg(l_tag, l_type));
            l_div->setFieldEdge(l_tag, M1Env::TEI_TAG_NAME_SIID);
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Div, l_div));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<%1> start").arg(l_tag);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && divLikeTags().contains(l_tok_name.toString())){
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
        }
        // title page lines (<titlePart>, <byline>, <docAuthor>, ...): block-level chunks holding inline sub-chunks,
        // label "[tag] joined text" set when the element closes
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && titlePageTags().contains(l_tok_name.toString())){
            const QString l_tag = l_tok_name.toString();
            const QString l_type = l_xml_reader.attributes().value("type").toString();
            const QString l_rend = l_xml_reader.attributes().value("rend").toString();
            const QString l_lang = l_xml_reader.attributes().value("xml:lang").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkHeading,
                                                     create_chunk(QString("[%1]").arg(l_tag), l_tag, l_type, "", "", l_rend, "", l_lang)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<%1 type=%2> start").arg(l_tag, l_type);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(!l_in_table && l_tt == QXmlStreamReader::EndElement && titlePageTags().contains(l_tok_name.toString())){
            const QString l_tag = l_tok_name.toString();
            cm_tei_elements_stack.top().item()->setText_lv1(QString("[%1] %2").arg(l_tag, cm_tei_elements_stack.top().joinedText()));
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
        }
        // </div>
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "div"){
            cm_tei_elements_stack.pop();

            cm_indent.chop(l_indent_count);
        }
        // <eg xml:space="preserve">: block of preformatted text (line breaks kept). The whole content is read at once
        // (sub-elements flattened, end element consumed) into a single Characters chunk owned by the TEIEG node
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "eg"){
            if(cm_tei_elements_stack.empty()) throw M1Env::M1Exception("<eg> outside any <div> (directly in <text>, <body>, <front> or <back>)", 1046);
            M1Store::Item_lv2* l_eg = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "<eg>");
            l_eg->setType(M1Env::TEXT_EG_SIID);
            cm_tei_elements_stack.top().item()->linkTo(l_eg, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            QString l_text = l_xml_reader.readElementText(QXmlStreamReader::IncludeChildElements);
            if(l_xml_reader.hasError()) throw M1Env::M1Exception(QString("<eg> could not be read: %1").arg(l_xml_reader.errorString()), 1045);
            // only the whitespace around the block goes (the line structure inside is kept)
            l_text = l_text.trimmed();
            if(l_text.length() > 0){
                cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Paragraph, l_eg));
                create_chunk(l_text, "Characters");
                cm_tei_elements_stack.pop();
            }
            // @xml:id / @ref of the start tag go to the <eg> node (see the end of the loop)
            cm_last_created = l_eg;
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<eg> %1 line(s)").arg(l_text.count('\n') + 1);
        }
        // <quote> in a <cit>, or in block position (directly in a <div> or the <body>): paragraph-level quote
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && l_tok_name == "quote" &&
                (cm_tei_elements_stack.empty() || cm_tei_elements_stack.top().type() == TEIEntityType::Div ||
                 cm_tei_elements_stack.top().type() == TEIEntityType::ChunkCit)){
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Paragraph, create_paragraph_quote(true)));

            qCDebug(g_cat_tei).noquote() << cm_indent << "<quote> start";
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // inline <quote> (in a <p>, <item>, <cell>, <hi>, ...): imported as a <q> (quotation marks stripped, see quoteMarkRuns())
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "quote"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_rend = l_xml_reader.attributes().value("rend").toString();
            QString l_lang = l_xml_reader.attributes().value("xml:lang").toString();

            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkQ, create_chunk("[q]", "q", l_type, "", "", l_rend, "", l_lang)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<quote> as <q> type=%1 rend=%2 xml:lang=%3 start").arg(l_type).arg(l_rend).arg(l_lang);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "quote" &&
                !cm_tei_elements_stack.empty() && cm_tei_elements_stack.top().type() == TEIEntityType::ChunkQ){
            QString l_joined_text = cm_tei_elements_stack.top().joinedText();
            cm_tei_elements_stack.top().item()->setText_lv1(QString("[q] %1").arg(l_joined_text));
            cm_tei_elements_stack.pop();
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_joined_text);
            cm_indent.chop(l_indent_count);
        }
        // <p>
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && l_tok_name == "p"){
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Paragraph, create_paragraph_quote()));

            qCDebug(g_cat_tei).noquote() << cm_indent << "<p> start";
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // </p> or </quote>
        else if(!l_in_table && l_tt == QXmlStreamReader::EndElement && (l_tok_name == "p" || l_tok_name == "quote")){
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
        }
        // <list>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "list"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_list(l_type)));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // <item>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "item"){
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_item()));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // <figure>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "figure"){
            cm_indent += QString(" ").repeated(l_indent_count);
            l_picture_path_pending = true;
        }
        // <graphic>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "graphic"){
            QString l_picture_path = l_xml_reader.attributes().value("url").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_figure(l_picture_path)));
            l_picture_path_pending = false;
        }
        // </figure>
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "figure"){
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
        }
        // <table>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "table"){
            // l_in_figure_table = true;
            int l_row_count = l_xml_reader.attributes().value("rows").toInt();
            int l_col_count = l_xml_reader.attributes().value("cols").toInt();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_table(l_row_count, l_col_count)));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // <row>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "row"){
            QString l_role = l_xml_reader.attributes().value("role").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_table_row(l_role)));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // <cell>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "cell"){
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::Table, create_table_cell()));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        // </table>, </row>, </cell>, </list>, </item>
        else if(l_tt == QXmlStreamReader::EndElement && (l_tok_name == "table" ||
                                                            l_tok_name == "row" ||
                                                            l_tok_name == "cell" ||
                                                            l_tok_name == "list" ||
                                                            l_tok_name == "item")){
            // l_in_figure_table = false;
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
        }
        // Chunks that accept sub-chunks
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && l_tok_name == "head"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkHeading, create_chunk(QString("Heading %1").arg(l_heading_number++), "head", l_type)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<head type=%1> start").arg(l_type);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && l_tok_name == "lg"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkStanza, create_chunk(QString("Stanza %1").arg(l_stanza_number++), "lg", l_type)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<lg type=%1> start").arg(l_type);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(!l_in_table && l_tt == QXmlStreamReader::StartElement && l_tok_name == "l"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkVerse, create_chunk(QString("Verse %1").arg(l_verse_number++), "l", l_type)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<l type=%1> start").arg(l_type);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(!l_in_table && l_tt == QXmlStreamReader::EndElement && (l_tok_name == "l" || l_tok_name == "lg" || l_tok_name == "head")){
            cm_tei_elements_stack.pop();

            cm_indent.chop(l_indent_count);
        }
        // <note>
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "note"){
            cm_indent += QString(" ").repeated(l_indent_count);
            l_note_type = l_xml_reader.attributes().value("type").toString();
            l_note_place = l_xml_reader.attributes().value("place").toString();
            l_note_n = l_xml_reader.attributes().value("n").toString();
            // no @n: number from the running note counter (1 = first <note> of the text)
            if(l_note_n.isEmpty()) l_note_n = QString::number(l_note_number);
            l_note_number++;
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkNote, create_chunk(QString("Note %1").arg(l_note_n), "note", l_note_type, l_note_n, l_note_place)));
        }
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "note"){
            cm_tei_elements_stack.pop();
            cm_indent.chop(l_indent_count);
            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<note type=%1 place=%2 n=%3> ... </note>")
                                                                                                     .arg(l_note_type).arg(l_note_place).arg(l_note_n);
            l_note_type = "";
            l_note_place = "";
            l_note_n = "";
        }
        // <hi> and the other highlighting-like inline elements (<foreign>, <span>, <formula>, <code>): same chunk structure,
        // the tag (TEI_TAG_NAME field) drives the rendering
        else if(l_tt == QXmlStreamReader::StartElement && g_hi_like_tags.contains(l_tok_name.toString())){
            QString l_tag = l_tok_name.toString();
            l_hi_type = l_xml_reader.attributes().value("type").toString();
            l_hi_rend = l_xml_reader.attributes().value("rend").toString();
            QString l_hi_lang = l_xml_reader.attributes().value("xml:lang").toString();
            QString l_label = QString("%1%2 %3").arg(l_tag.left(1).toUpper()).arg(l_tag.mid(1)).arg(l_hi_number++);
            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkHi, create_chunk(l_label, l_tag, l_hi_type, "", "", l_hi_rend, "", l_hi_lang)));
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && g_hi_like_tags.contains(l_tok_name.toString())){
            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<hi type=%1 rend=%2> ... </hi>").arg(l_hi_type).arg(l_hi_rend);
            l_hi_type = "";
            l_hi_rend = "";
            QString l_hi_joined_text = cm_tei_elements_stack.top().joinedText();
            cm_tei_elements_stack.pop();
            // <hi> inside <name>/<term>/<title>: its text belongs to the enclosing label
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_hi_joined_text);
            cm_indent.chop(l_indent_count);
        }
        // <cit>: quotation (<quote>) + its source (<bibl>), container. <bibl>: bibliographic reference,
        // inline container (may hold <author>, <title>, <date>, ... and even a nested <bibl>).
        // Label "[cit]/[bibl] joined text" set when the element closes
        else if(l_tt == QXmlStreamReader::StartElement && (l_tok_name == "cit" || l_tok_name == "bibl")){
            QString l_tag = l_tok_name.toString();
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_lang = l_xml_reader.attributes().value("xml:lang").toString();
            QString l_xml_id = l_xml_reader.attributes().value("xml:id").toString();

            cm_tei_elements_stack.push(TEIStackLevel(l_tag == "cit" ? TEIEntityType::ChunkCit : TEIEntityType::ChunkBibl,
                                                     create_chunk(QString("[%1]").arg(l_tag), l_tag, l_type, "", "", "", l_xml_id, l_lang)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<%1> start").arg(l_tag);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && (l_tok_name == "cit" || l_tok_name == "bibl")){
            QString l_tag = l_tok_name.toString();
            QString l_joined_text = cm_tei_elements_stack.top().joinedText();
            cm_tei_elements_stack.top().item()->setText_lv1(QString("[%1] %2").arg(l_tag).arg(l_joined_text));
            cm_tei_elements_stack.pop();
            // the text of a <bibl> is also part of the text of its parent (<cit>, enclosing <bibl>, ...)
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_joined_text);

            cm_indent.chop(l_indent_count);
            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<%1> ... </%1> [%2]").arg(l_tag).arg(l_joined_text);
        }
        // child-less chunks (bibliographic components + <author>): the whole element text is read at
        // once (readElementText() also consumes the end element) and becomes the chunk label.
        // Their specific attributes are stored in fields
        else if(l_tt == QXmlStreamReader::StartElement && (l_tok_name == "publisher" ||
                                                             l_tok_name == "date" ||
                                                             l_tok_name == "pubPlace" ||
                                                             l_tok_name == "citedRange" ||
                                                             l_tok_name == "biblScope" ||
                                                             l_tok_name == "ref" ||
                                                             l_tok_name == "author")){
            QString l_tag = l_tok_name.toString();
            QXmlStreamAttributes l_attr = l_xml_reader.attributes();
            QString l_type = l_attr.value("type").toString();
            QString l_lang = l_attr.value("xml:lang").toString();
            QString l_xml_id = l_attr.value("xml:id").toString();
            QString l_when = l_attr.value("when").toString();
            QString l_unit = l_attr.value("unit").toString();
            QString l_target = l_attr.value("target").toString();
            QString l_ref = l_attr.value("ref").toString();

            QString l_text = l_xml_reader.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
            if(l_xml_reader.hasError()) throw M1Env::M1Exception(QString("<%1> could not be read: %2").arg(l_tag).arg(l_xml_reader.errorString()), 1041);

            M1Store::Item_lv2* l_chunk = create_chunk(l_text, l_tag, l_type, "", "", "", l_xml_id, l_lang);
            if(l_when.length() > 0) l_chunk->setFieldEdge(l_when, M1Env::TEI_WHEN_ATTR_SIID);
            if(l_unit.length() > 0) l_chunk->setFieldEdge(l_unit, M1Env::TEI_UNIT_ATTR_SIID);
            if(l_target.length() > 0) l_chunk->setFieldEdge(l_target, M1Env::TEI_TARGET_ATTR_SIID);
            if(l_ref.length() > 0) l_chunk->setFieldEdge(l_ref, M1Env::TEI_REF_ATTR_SIID);
            // <author> --> occurrence of the lexicon entry of its person (none if not in <listPerson>, see preScan())
            if(l_tag == "author"){
                M1Store::Item_lv2* l_entry = lexiconOccurrence(l_chunk, setNameTermKey(l_chunk, l_xml_id, l_ref), l_lang);
                if(l_entry != nullptr) updateLexiconLabel(l_entry, l_text);
            }
            // no Characters token for this text will reach the main loop --> add it to the enclosing label here
            cm_tei_elements_stack.top().appendText(l_text);

            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<%1>%2").arg(l_tag).arg(l_text);
        }
        // <q>: inline quotation, container (may hold <name>, <term>, nested <q>, ...). The quotation
        // marks are not part of the source text, they are added when rendering. Label "[q] joined text"
        // set when the element closes
        else if(l_tt == QXmlStreamReader::StartElement && l_tok_name == "q"){
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_rend = l_xml_reader.attributes().value("rend").toString();
            QString l_lang = l_xml_reader.attributes().value("xml:lang").toString();

            cm_tei_elements_stack.push(TEIStackLevel(TEIEntityType::ChunkQ, create_chunk("[q]", "q", l_type, "", "", l_rend, "", l_lang)));
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<q type=%1 rend=%2 xml:lang=%3> start").arg(l_type).arg(l_rend).arg(l_lang);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && l_tok_name == "q"){
            QString l_joined_text = cm_tei_elements_stack.top().joinedText();
            cm_tei_elements_stack.top().item()->setText_lv1(QString("[q] %1").arg(l_joined_text));
            cm_tei_elements_stack.pop();
            // the text of this element is also part of the text of its parent (e.g. <q> inside <name>)
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_joined_text);

            cm_indent.chop(l_indent_count);
            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<q> ... </q> [%1]").arg(l_joined_text);
        }
        // <name>, <term> and in-text <title>: containers (they may hold <q>, <name>, ... and
        // may even begin with a sub-element). Their text is held by Characters sub-chunks;
        // their label "[tag] joined text" is only set when the element closes
        else if(l_tt == QXmlStreamReader::StartElement && (l_tok_name == "name" || l_tok_name == "term" || l_tok_name == "title")){
            QString l_tag = l_tok_name.toString();
            QString l_type = l_xml_reader.attributes().value("type").toString();
            QString l_attr_n = l_xml_reader.attributes().value("n").toString();
            QString l_lang = l_xml_reader.attributes().value("xml:lang").toString();
            TEIEntityType l_entity_type = (l_tag == "name") ? TEIEntityType::ChunkName :
                                          (l_tag == "term") ? TEIEntityType::ChunkTerm : TEIEntityType::ChunkTitle;

            QString l_rend = l_xml_reader.attributes().value("rend").toString();
            QString l_level = l_xml_reader.attributes().value("level").toString();

            M1Store::Item_lv2* l_chunk = create_chunk(QString("[%1]").arg(l_tag), l_tag, l_type, l_attr_n, "", l_rend, "", l_lang);
            // @level: <title> in a <bibl> (m = monograph, j = journal, a = article, ...)
            if(l_level.length() > 0) l_chunk->setFieldEdge(l_level, M1Env::TEI_LEVEL_ATTR_SIID);
            // key of <name> and <term> (not <title>) --> occurrence of its lexicon entry
            M1Store::Item_lv2* l_lex_entry = nullptr;
            bool l_generate_key = false;
            if(l_tag != "title"){
                QString l_key = setNameTermKey(l_chunk,
                                               l_xml_reader.attributes().value("xml:id").toString(),
                                               l_xml_reader.attributes().value("ref").toString());
                // <term> without key: key generated from its text when it closes
                if(l_key.isEmpty() && l_tag == "term") l_generate_key = true;
                else l_lex_entry = lexiconOccurrence(l_chunk, l_key, l_lang);
            }
            cm_tei_elements_stack.push(TEIStackLevel(l_entity_type, l_chunk));
            if(l_generate_key) cm_tei_elements_stack.top().setGenerateKey(l_lang);
            // label of the entry completed when the element closes (its text is only known then)
            cm_tei_elements_stack.top().setLexEntry(l_lex_entry);
            qCDebug(g_cat_tei).noquote() << cm_indent << QString("<%1 type=%2 n=%3 xml:lang=%4> start").arg(l_tag).arg(l_type).arg(l_attr_n).arg(l_lang);
            cm_indent += QString(" ").repeated(l_indent_count);
        }
        else if(l_tt == QXmlStreamReader::EndElement && (l_tok_name == "name" || l_tok_name == "term" || l_tok_name == "title")){
            QString l_tag = l_tok_name.toString();
            QString l_joined_text = cm_tei_elements_stack.top().joinedText();
            cm_tei_elements_stack.top().item()->setText_lv1(QString("[%1] %2").arg(l_tag).arg(l_joined_text));
            // <term> without key: key from its text, entry in the "terms" folder of the work (shared by all the
            // occurrences of the same text in the work)
            if(cm_tei_elements_stack.top().generateKey()){
                QString l_key = generatedTermKey(l_joined_text);
                if(l_key.length() > 0){
                    cm_tei_elements_stack.top().item()->setFieldEdge(l_key, M1Env::TEI_NAME_TERM_KEY_SIID);
                    cm_tei_elements_stack.top().setLexEntry(
                        lexiconOccurrence(cm_tei_elements_stack.top().item(), l_key, cm_tei_elements_stack.top().generateKeyLang(), "term"));
                }
            }
            if(cm_tei_elements_stack.top().lexEntry() != nullptr) updateLexiconLabel(cm_tei_elements_stack.top().lexEntry(), l_joined_text);
            cm_tei_elements_stack.pop();
            // the text of this element is also part of the text of its parent (e.g. <name> inside <title>)
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_joined_text);

            cm_indent.chop(l_indent_count);
            qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) << QString("<%1> ... </%1> [%2]").arg(l_tag).arg(l_joined_text);
        }
        // Independent Character sequences (as sub-chunks)
        else if(l_tt == QXmlStreamReader::Characters){
            QString l_text_raw = l_xml_reader.text().toString();

            // quotation marks of an inline <quote> (imported as <q>, which adds them when rendered)
            const int l_strip = l_quote_mark_runs.value(l_xml_reader.characterOffset(), 0);
            if(l_strip & 1){
                const qsizetype l_pos = l_text_raw.indexOf(QRegularExpression("\\S"));
                if(l_pos >= 0) l_text_raw.remove(l_pos, 1);
            }
            if(l_strip & 2){
                const qsizetype l_pos = l_text_raw.lastIndexOf(QRegularExpression("\\S"));
                if(l_pos >= 0) l_text_raw.remove(l_pos, 1);
            }

            // full text (glued punctuation included) for the label of an enclosing <name>/<term>/<title>
            if(!cm_tei_elements_stack.empty()) cm_tei_elements_stack.top().appendText(l_text_raw.trimmed());

            // a text run starting with punctuation sign(s) that are either immediately followed by a
            // space or make up the whole run means that punctuation is glued to whatever precedes it
            // in the source (e.g. "</hi>. Next sentence" or "2020</date>)</bibl>") : it belongs to
            // the *previous* chunk's PCTRT field, not to this one
            static const QString l_trailing_punct_chars = QStringLiteral(".,;:!?)]}»›\"'’”");
            int l_punct_len = 0;
            while(l_punct_len < l_text_raw.length() && l_trailing_punct_chars.contains(l_text_raw.at(l_punct_len)))
                l_punct_len++;
            if(l_punct_len > 0 && (l_punct_len == l_text_raw.length() || l_text_raw.at(l_punct_len).isSpace()) &&
               !cm_tei_elements_stack.empty() && cm_tei_elements_stack.top().lastChild() != nullptr){
                cm_tei_elements_stack.top().lastChild()->setFieldEdge(l_text_raw.left(l_punct_len), M1Env::PCTRT_SIID);
                l_text_raw = l_text_raw.mid(l_punct_len);
            }

            // opening bracket(s) left pending by a previous run (only separated from this one by a comment or
            // the like): given back to this run
            if(!cm_tei_elements_stack.empty() && cm_tei_elements_stack.top().pendingOpener().length() > 0){
                l_text_raw = cm_tei_elements_stack.top().pendingOpener() + l_text_raw;
                cm_tei_elements_stack.top().setPendingOpener("");
            }

            // mirror of the above: opening bracket(s)/quote(s) ending the run, preceded by whitespace or making up
            // the whole run, are glued to what follows (e.g. "see (<bibl>" or "</q> (<bibl>"): held pending and
            // put in the PCTLF of the next chunk if it is an inline element (see create_chunk() and the top of the loop)
            static const QString l_leading_punct_chars = QStringLiteral("([{«‹“‘");
            QString l_opener;
            if(!cm_tei_elements_stack.empty()){
                int l_open_start = l_text_raw.length();
                while(l_open_start > 0 && l_leading_punct_chars.contains(l_text_raw.at(l_open_start - 1)))
                    l_open_start--;
                if(l_open_start < l_text_raw.length() && (l_open_start == 0 || l_text_raw.at(l_open_start - 1).isSpace())){
                    l_opener = l_text_raw.mid(l_open_start);
                    l_text_raw = l_text_raw.left(l_open_start);
                }
            }

            QString l_text = l_text_raw.trimmed();
            if(l_text.length() > 0){
                // leading space iff whitespace before this run's text, either at its start or at the end
                // of a previous run (e.g. "</name> <term>" or split Characters tokens)
                if(l_text_raw.at(0).isSpace()) cm_tei_elements_stack.top().setSpacePending(true);
                create_chunk(l_text, "Characters");
                qCDebug(g_cat_tei).noquote() << cm_indent << "Characters: " << M1Store::StorageStatic::maxLengthChop(l_text, 50);
            }
            // whitespace at the end of this run (or a whitespace-only run) separates the next chunk from
            // what precedes it. If the run was only glued punctuation (no whitespace), nothing pending
            if(!cm_tei_elements_stack.empty() && l_text_raw.length() > 0 && l_text_raw.at(l_text_raw.length() - 1).isSpace())
                cm_tei_elements_stack.top().setSpacePending(true);
            // whitespace before the opener (if any) has just been recorded above --> it becomes the " " of " ("
            if(l_opener.length() > 0) cm_tei_elements_stack.top().setPendingOpener(l_opener);
        }

        // store @xml:id (TEXID, or TEIID for the elements having a GUID) and @ref (TEREF) of this start tag, if any, on the
        // node created for it
        if(l_tt == QXmlStreamReader::StartElement){
            if(l_start_tag == "figure"){
                // no node yet (created by the following <graphic>)
                l_figure_xml_id = l_start_xml_id;
                l_figure_ref = l_start_ref;
            }
            else{
                if(l_start_tag == "graphic"){
                    // the figure node stands for both <figure> and <graphic>: the <graphic> attributes take precedence
                    // (but the GUID is that of the <figure>)
                    if(l_figure_xml_id.length() > 0) l_start_xml_id = l_figure_xml_id;
                    if(l_start_ref.length() == 0) l_start_ref = l_figure_ref;
                    l_figure_xml_id.clear();
                    l_figure_ref.clear();
                }
                // GUID of the file (checked by preScan()), new one in append mode (see appendToText())
                if(cm_last_created != nullptr && (isGuidTag(l_start_tag) || l_start_tag == "graphic")){
                    const QString l_guid = guidFromXmlId(l_start_xml_id);
                    if(l_guid.length() > 0) cm_last_created->setFieldEdge(l_guid, M1Env::TEI_GUID_SIID);
                    else setNewGuid(cm_last_created);
                    l_start_xml_id.clear();
                }
                if(l_start_xml_id.length() > 0 || l_start_ref.length() > 0){
                    if(cm_last_created != nullptr){
                        if(l_start_xml_id.length() > 0) cm_last_created->setFieldEdge(l_start_xml_id, M1Env::TEI_XMLID_ATTR_SIID);
                        if(l_start_ref.length() > 0) cm_last_created->setFieldEdge(l_start_ref, M1Env::TEI_REF_ATTR_SIID);
                    }
                    else qCDebug(g_cat_tei).noquote() << cm_indent << QString("<%1 xml:id=\"%2\" ref=\"%3\"> no node created for this element --> attributes not stored")
                                                         .arg(l_start_tag).arg(l_start_xml_id).arg(l_start_ref);
                }
            }
        }
    }

    // authors of a new work whose Person was only created by the body (see linkTextToWork())
    if(cm_work != nullptr)
        for(const QString& l_key : std::as_const(cm_pending_work_authors)){
            M1Store::Item_lv2* l_person = getPersonForAuthor(l_key);
            // not cited in the body: created from its definition in <listPerson>
            if(l_person == nullptr) l_person = getPersonFromKey(l_key);
            if(l_person != nullptr)
                cm_work->linkTo(l_person, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
        }
    cm_pending_work_authors.clear();
    // same for the authors of the text (see linkTextAuthor())
    for(const auto& l_author : std::as_const(cm_pending_text_authors)) linkTextAuthor(cm_text_root, l_author.first, l_author.second, true);
    cm_pending_text_authors.clear();
}

// if(l_tt_interp != QXmlStreamReader::Characters) throw M1Env::M1Exception("<interp type=morphology> not followed by Characters", 1018);

// QString l_form_text = l_xml_reader.text().toString().trimmed();

// void M1MidPlane::TEIInterface::loadTei2(const QString& p_file_path){
//     qCDebug(g_cat_tei) << "Attempting to load" << p_file_path;
//     if(QFile::exists(p_file_path)){
//         loadTeiInternal2(p_file_path);
//     }
//     else qCDebug(g_cat_tei) << p_file_path << " does not exist";
// }
// void M1MidPlane::TEIInterface::loadTei3(const QString& p_file_path){
//     qCDebug(g_cat_tei) << "Attempting to load" << p_file_path;
//     if(QFile::exists(p_file_path)){
//         loadTeiInternal3(p_file_path);
//     }
//     else qCDebug(g_cat_tei) << p_file_path << " does not exist";
// }

/**
 * @brief M1MidPlane::TEIInterface::loadTeiInternal2
 * @param p_file_path
 * @param p_validate_only
 */
// void M1MidPlane::TEIInterface::loadTeiInternal3(const QString& p_file_path, bool p_validate_only){
//     // QXmlStreamReader l_xml;
//     QFile l_fin_tei(p_file_path);
//     qCDebug(g_cat_tei) << "Exists: " << l_fin_tei.exists();

//     // std::cout << "msg";
//     // std::cout << "msg" << QString("Loading File %1").arg(p_file_path).toUtf8().constData();
//     printf("%s\n", QString("Loading File %1").arg(p_file_path).toUtf8().constData());

//     // the xml stream parse
//     if (!l_fin_tei.open(QIODevice::ReadOnly | QIODevice::Text)) {
//         qWarning() << "Failed to open file for reading:" << l_fin_tei.errorString();
//         std::_Exit(0);
//     }

//     int l_indent_count = 4;
//     QXmlStreamReader l_xml_reader(&l_fin_tei);

//     QString l_cur_section;
//     QString l_cur_stephanus;
//     QString l_cur_para;
//     QString l_cur_q;
//     QString l_trailing_text;

//     while (!l_xml_reader.atEnd()) {
//         QXmlStreamReader::TokenType l_tok_type = l_xml_reader.readNext();
//         QStringView l_tok_name = l_xml_reader.name();
//         if(l_tok_type != QXmlStreamReader::Characters) qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tok_type << l_tok_name <<
//                 "H:" << l_cur_section << l_cur_stephanus << l_cur_para << l_cur_q;

//         if(l_tok_type == QXmlStreamReader::Characters) l_trailing_text = l_xml_reader.text().toString().trimmed();
//     }
// }
// /**
//  * @brief M1MidPlane::TEIInterface::loadTeiInternal2
//  * @param p_file_path
//  * @param p_validate_only
//  */
// void M1MidPlane::TEIInterface::loadTeiInternal2(const QString& p_file_path, bool p_validate_only){
//     // QXmlStreamReader l_xml;
//     QFile l_fin_tei(p_file_path);
//     qCDebug(g_cat_tei) << "Exists: " << l_fin_tei.exists();

//     // std::cout << "msg";
//     // std::cout << "msg" << QString("Loading File %1").arg(p_file_path).toUtf8().constData();
//     printf("%s\n", QString("Loading File %1").arg(p_file_path).toUtf8().constData());

//     // the xml stream parse
//     if (!l_fin_tei.open(QIODevice::ReadOnly | QIODevice::Text)) {
//         qWarning() << "Failed to open file for reading:" << l_fin_tei.errorString();
//         std::_Exit(0);
//     }

//     int l_indent_count = 4;
//     QXmlStreamReader l_xml_reader(&l_fin_tei);
//     QString l_title;
//     QString l_sub_title;
//     QString l_alt_title;
//     QString l_cur_section;
//     QString l_cur_stephanus;
//     QString l_cur_para;
//     QString l_cur_q;
//     QString l_trailing_text;
//     typedef std::array<QString, 3> StringTriplet;
//     QList<StringTriplet> l_cur_word_list;

//     bool l_found_title = false;
//     bool l_in_titleStmt = false;
//     bool l_in_q_spoken = false;

//     while (!l_xml_reader.atEnd()) {
//         QXmlStreamReader::TokenType l_tok_type = l_xml_reader.readNext();
//         QStringView l_tok_name = l_xml_reader.name();
//         if(l_tok_type != QXmlStreamReader::Characters) qCDebug(g_cat_tei).noquote() << cm_indent << "Token Type: " << l_tok_type << l_tok_name <<
//                 "H:" << l_cur_section << l_cur_stephanus << l_cur_para << l_cur_q;

//         if(l_tok_type == QXmlStreamReader::Characters) l_trailing_text = l_xml_reader.text().toString().trimmed();
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "titleStmt") l_in_titleStmt = true;
//         if(l_tok_type == QXmlStreamReader::EndElement && l_tok_name == "titleStmt") l_in_titleStmt = false;
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "title" && l_in_titleStmt){
//             QString l_type = l_xml_reader.attributes().value("type").toString();

//             QXmlStreamReader::TokenType l_tt_title = l_xml_reader.readNext();
//             if(l_tt_title != QXmlStreamReader::Characters) throw M1Env::M1Exception("<title> not followed by Characters", 1000);
//             QString l_title_text = l_xml_reader.text().toString().trimmed();
//             qCDebug(g_cat_tei).noquote() << cm_indent << QString("<title type=\"%1\"> [%2]").arg(l_type).arg(l_title_text);

//             if(l_type == "main" || l_type == "") {
//                 l_title = l_title_text;
//                 l_found_title  = true;
//             }
//             else if(l_type == "sub") l_sub_title = l_title_text;
//             else if(l_type == "alt") l_alt_title = l_title_text;

//             // qCDebug(g_cat_tei).noquote() << l_title << l_sub_title << l_alt_title;
//         }
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "div"){
//             // <div type="textpart" subtype="book" n="5">
//             // <div type="textpart" subtype="section" resp="perseus" n="449">
//             cm_indent += QString(" ").repeated(l_indent_count);
//             QString l_type = l_xml_reader.attributes().value("type").toString();
//             if(l_type == "textpart"){
//                 QString l_subtype = l_xml_reader.attributes().value("subtype").toString();
//                 if(l_subtype == "section") l_cur_section = l_xml_reader.attributes().value("n").toString();
//             }
//         }
//         if(l_tok_type == QXmlStreamReader::EndElement && l_tok_name == "div"){
//             for (const auto &l_triplet : l_cur_word_list)
//                 qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) <<
//                     QString(">>A> %1 %2%3").arg(l_triplet[0]).arg(l_triplet[1]).arg(l_triplet[2].length() > 0 ? " --> " + l_triplet[2] : "");
//             l_cur_word_list.clear();
//             cm_indent.chop(l_indent_count);
//         }
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "milestone"){
//             // cm_indent += QString(" ").repeated(l_indent_count);
//             // <milestone unit="page" resp="Stephanus" n="449" xml:id="eng_ms_page_449" />
//             // <milestone unit="section" resp="Stephanus" n="449a" xml:id="eng_ms_section_449a" />
//             // <milestone ed="P" unit="para" xml:id="eng_ms_para_0" />
//             QString l_unit = l_xml_reader.attributes().value("unit").toString();
//             if(l_trailing_text.length() > 0 && (l_unit == "section" || l_unit == "para"))
//                 qCDebug(g_cat_tei).noquote() << cm_indent << QString("previous milestone trailing: %1").arg(l_trailing_text);

//             for (const auto &l_triplet : l_cur_word_list)
//                 qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) <<
//                     QString(">>B> %1 %2%3").arg(l_triplet[0]).arg(l_triplet[1]).arg(l_triplet[2].length() > 0 ? " --> " + l_triplet[2] : "");
//             l_cur_word_list.clear();

//             qCDebug(g_cat_tei).noquote() << cm_indent << QString("<milestone unit=\"%1\">").arg(l_unit);
//             if(l_unit == "section") l_cur_stephanus = l_xml_reader.attributes().value("xml:id").toString().replace("eng_ms_section_", "S");
//             if(l_unit == "para") l_cur_para = l_xml_reader.attributes().value("xml:id").toString().replace("eng_ms_para_", "ep_");
//         }
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "q"){
//             // <q type="spoken"
//             QString l_type = l_xml_reader.attributes().value("type").toString();

//             if(l_type == "spoken"){
//                 if(l_trailing_text.length() > 0)
//                     qCDebug(g_cat_tei).noquote() << cm_indent << QString("trailing text before <q>: %1").arg(l_trailing_text);

//                 for (const auto &l_triplet : l_cur_word_list)
//                     qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) <<
//                         QString(">>C> %1 %2%3").arg(l_triplet[0]).arg(l_triplet[1]).arg(l_triplet[2].length() > 0 ? " --> " + l_triplet[2] : "");
//                 l_cur_word_list.clear();

//                 l_cur_q = l_xml_reader.attributes().value("xml:id").toString();
//                 cm_indent += QString(" ").repeated(l_indent_count);
//                 l_in_q_spoken = true;
//             }
//         }
//         if(l_tok_type == QXmlStreamReader::EndElement && l_tok_name == "q" && l_in_q_spoken){
//             qCDebug(g_cat_tei).noquote() << cm_indent << QString("<q> trailing: %1").arg(l_trailing_text);

//             for (const auto &l_triplet : l_cur_word_list)
//                 qCDebug(g_cat_tei).noquote() << cm_indent + QString(" ").repeated(l_indent_count) <<
//                     QString(">>D> %1 %2%3").arg(l_triplet[0]).arg(l_triplet[1]).arg(l_triplet[2].length() > 0 ? " --> " + l_triplet[2] : "");
//             l_cur_word_list.clear();

//             cm_indent.chop(l_indent_count);
//             l_in_q_spoken = false;
//         }
//         if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "w"){
//             // <w xml:id="eng_450_50" corresp="#eng_ms_page_450 #eng_ms_section_450a #eng_ms_para_0">Thrasymachus,<link target="#grc_450_41 #eng_450_50" /></w>
//             QString l_w_id = l_xml_reader.attributes().value("xml:id").toString();

//             QXmlStreamReader::TokenType l_tok_type = l_xml_reader.readNext();
//             if(l_tok_type != QXmlStreamReader::Characters) throw M1Env::M1Exception("<w> not followed by Characters", 1000);
//             QString l_w_content = l_xml_reader.text().toString().trimmed();

//             QString l_link_id;
//             l_tok_type = l_xml_reader.readNext();
//             QStringView l_tok_name = l_xml_reader.name();
//             if(l_tok_type == QXmlStreamReader::StartElement && l_tok_name == "link"){
//                 // <link target="#grc_450_39 #eng_450_49" />
//                 QString l_target = l_xml_reader.attributes().value("target").toString();
//                 if(l_w_id.contains("eng_")) l_link_id = l_target.replace(g_re_remove_eng, "").trimmed().replace("#", "");
//                 else l_link_id = l_target.replace(g_re_remove_grc, "").trimmed().replace("#", "");
//             }
//             l_cur_word_list.append({l_w_id, l_w_content, l_link_id});

//             qCDebug(g_cat_tei).noquote() << cm_indent << QString("<w id=\"%1\"> %2 --> %3").arg(l_w_id).arg(l_w_content).arg(l_link_id);
//         }
//     }
// }
