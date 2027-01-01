#include "m1C_tei_interface.h"
#include "m1A_constants.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"

#include <QFile>
#include <QHash>
#include <QSaveFile>
#include <QSet>
#include <QStringDecoder>
#include <QRegularExpression>
#include <QUuid>

#include <functional>

/**
 * @file m1C_tei_ids.cpp
 * @brief GUIDs and composite keys of the TEI texts (class TEIInterface)
 *
 * - <div> (and the <div>-like containers), <p>, <head>, <quote>, <q>, <figure>, <row> and <item>: @xml:id = "_" + GUID (an
 *   XML name cannot begin with a digit). The GUID, without the "_", is in the TEIID field
 * - texts and works: @xml:id = key + "_" + GUID, as a whole in the TEXID field
 * - <name>, <term> and <author>: key in @ref only; the @xml:id is that of the definition in the header lists
 *
 * New elements get a random GUID. Those of what existed before the GUIDs are computed (UUID version 5) from the key of the
 * text and the content of the element, so that the graph (migrateToGuids()) and the TEI files (update_tei_ids.py in
 * "XML TEI Imports") get the same ones independently. THE TWO IMPLEMENTATIONS MUST AGREE.
 */

/// name space of the computed GUIDs (same value in update_tei_ids.py)
static const QUuid g_guid_namespace("{6d0f1c52-8a3e-4b7d-9c41-2f5be07a9d13}");
static const char* g_guid_pattern = "[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}";

/// letters and digits only: independent of the spacing, of the punctuation fields and of the quotation marks stripped at import
static QString lettersAndDigits(const QString& p_text){
    QString l_ret;
    for(const QChar l_c : p_text)
        if(l_c.isLetterOrNumber()) l_ret += l_c;
    return l_ret;
}

/// live full-edge children (OWNS) of a TEI node that are TEI body nodes, in document order
static QList<M1Store::Item_lv2*> bodyChildren(const M1Store::Item_lv2* p_node){
    QList<M1Store::Item_lv2*> l_ret;
    for(M1Store::Item_lv2_iterator l_it = p_node->getIteratorAuto(); !l_it.beyondEnd(); l_it.next()){
        if(!l_it.at()->isFullEdge() || l_it.at()->isDead() || !l_it.at()->isOfType(M1Env::OWNS_SIID)) continue;
        M1Store::Item_lv2* l_child = l_it.at()->getTarget_lv2();
        for(const M1Env::SpecialItemID l_type : {M1Env::TEXT_CHUNK_SIID, M1Env::TEXT_DIV_SIID, M1Env::TEXT_PARA_SIID, M1Env::TEXT_LIST_SIID,
                                                 M1Env::TEXT_ITEM_SIID, M1Env::TEXT_TABLE_SIID, M1Env::TEXT_ROW_SIID, M1Env::TEXT_CELL_SIID,
                                                 M1Env::TEXT_FIGURE_SIID, M1Env::TEXT_QUOTE_SIID, M1Env::TEXT_EG_SIID})
            if(l_child->isOfType(l_type)){
                l_ret.append(l_child);
                break;
            }
    }
    return l_ret;
}

/// a TEI body node with what the migration needs, each read once from the graph (reads are slow in builds with function tracing)
struct BodyNode{
    M1Store::Item_lv2* m_item = nullptr;
    QString m_tag;                  ///< chunks: TETAG field; others: see TEIInterface::guidTagOf()
    bool m_is_chunk = false;
    bool m_generated_head = false;  ///< "Question:" / "Answer:" made by the importer: not in the TEI files (see TEI_DivInterp::teiExportsChild())
    QString m_content;              ///< text, sub-elements included, letters and digits only
    QList<BodyNode> m_children;
};

/// reads a TEI node and its whole subtree
static BodyNode readBody(M1Store::Item_lv2* p_item){
    static const QStringList ls_text_tags{"", "Characters", "publisher", "date", "pubPlace", "citedRange", "biblScope", "ref", "author"};
    static const QRegularExpression ls_re_prefix("^\\[[A-Za-z]+\\]\\s*");
    BodyNode l_ret;
    l_ret.m_item = p_item;
    l_ret.m_is_chunk = p_item->isOfType(M1Env::TEXT_CHUNK_SIID);
    l_ret.m_tag = l_ret.m_is_chunk ? p_item->getField(M1Env::TEI_TAG_NAME_SIID) : M1MidPlane::TEIInterface::guidTagOf(p_item);
    if(l_ret.m_tag == "figure") l_ret.m_content = lettersAndDigits(p_item->getField(M1Env::TEI_GRAPHIC_SIID));
    // plain text: no children
    if(!l_ret.m_is_chunk || l_ret.m_tag != "Characters")
        for(M1Store::Item_lv2* l_child : bodyChildren(p_item)) l_ret.m_children.append(readBody(l_child));

    if(l_ret.m_tag == "div"){
        const QString l_type = p_item->getField(M1Env::TEI_TYPE_ATTR_SIID);
        if(l_type == "question" || l_type == "answer")
            for(BodyNode& l_child : l_ret.m_children)
                l_child.m_generated_head = l_child.m_is_chunk && l_child.m_tag == "head" && l_child.m_children.size() == 1 &&
                                           QString(l_child.m_children.first().m_item->text()) == (l_type == "question" ? "Question:" : "Answer:");
    }
    for(const BodyNode& l_child : std::as_const(l_ret.m_children))
        if(!l_child.m_generated_head) l_ret.m_content += l_child.m_content;

    if(l_ret.m_is_chunk && l_ret.m_children.isEmpty()){
        const QString l_label = p_item->text();
        if(ls_text_tags.contains(l_ret.m_tag)) l_ret.m_content = lettersAndDigits(l_label);
        else{
            // childless container: "[tag] text" (see TEI_ChunkInterp::getTEIXMLVirtual())
            const QRegularExpressionMatch l_m = ls_re_prefix.match(l_label);
            if(l_m.hasMatch()) l_ret.m_content = lettersAndDigits(l_label.mid(l_m.capturedLength()));
        }
    }
    return l_ret;
}

/**
 * @brief The tag of a node if its elements have a GUID (see isGuidTag())
 * @return "div", "p", "head", ... or "" if the node has no GUID
 */
QString M1MidPlane::TEIInterface::guidTagOf(const M1Store::Item_lv2* p_node){
    if(p_node->isOfType(M1Env::TEXT_CHUNK_SIID)){
        const QString l_tag = p_node->getField(M1Env::TEI_TAG_NAME_SIID);
        return isGuidTag(l_tag) ? l_tag : QString();
    }
    if(p_node->isOfType(M1Env::TEXT_DIV_SIID)){
        const QString l_tag = p_node->getField(M1Env::TEI_TAG_NAME_SIID);
        return l_tag.isEmpty() ? QString("div") : l_tag;
    }
    if(p_node->isOfType(M1Env::TEXT_PARA_SIID)) return "p";
    if(p_node->isOfType(M1Env::TEXT_QUOTE_SIID)) return "quote";
    if(p_node->isOfType(M1Env::TEXT_FIGURE_SIID)) return "figure";
    if(p_node->isOfType(M1Env::TEXT_ROW_SIID)) return "row";
    if(p_node->isOfType(M1Env::TEXT_ITEM_SIID)) return "item";
    return QString();
}

/**
 * @brief The GUID held by the @xml:id of an element ("_" + GUID)
 * @return the GUID, "" if the @xml:id is not of this form
 */
QString M1MidPlane::TEIInterface::guidFromXmlId(const QString& p_xml_id){
    static const QRegularExpression ls_re(QString("^_(%1)$").arg(g_guid_pattern));
    return ls_re.match(p_xml_id).captured(1);
}

/**
 * @brief GUID computed from the content of an element (same rule in update_tei_ids.py)
 * @param p_text_key key of the text, without its GUID
 * @param p_tag tag of the element (<q>: same as <quote>, the importer turns the inline <quote>s into <q>)
 * @param p_content its text (only the letters and digits count)
 * @param p_occurrence 1 for the first element of the text having this tag and content, 2 for the second one, ...
 * @return the GUID
 */
QString M1MidPlane::TEIInterface::contentGuid(const QString& p_text_key, const QString& p_tag, const QString& p_content, const int p_occurrence){
    return QUuid::createUuidV5(g_guid_namespace, QString("%1|%2|%3|%4").arg(p_text_key, p_tag == "q" ? QString("quote") : p_tag,
                                                                           QString::number(p_occurrence), lettersAndDigits(p_content)))
        .toString(QUuid::WithoutBraces);
}

/**
 * @brief Gives a new random GUID to a node which has just been created. Nothing is done if its element takes none
 */
void M1MidPlane::TEIInterface::setNewGuid(M1Store::Item_lv2* p_node){
    if(guidTagOf(p_node).length() > 0) p_node->setFieldEdge(QUuid::createUuid().toString(QUuid::WithoutBraces), M1Env::TEI_GUID_SIID);
}

/**
 * @brief true if a text or work key is of the form key + "_" + GUID
 */
bool M1MidPlane::TEIInterface::isCompositeKey(const QString& p_key){return bareKey(p_key).length() < p_key.length();}

/**
 * @brief A text or work key without its GUID (unchanged if it has none)
 */
QString M1MidPlane::TEIInterface::bareKey(const QString& p_key){
    static const QRegularExpression ls_re(QString("^(.+)_%1$").arg(g_guid_pattern));
    const QRegularExpressionMatch l_m = ls_re.match(p_key);
    return l_m.hasMatch() ? l_m.captured(1) : p_key;
}

/**
 * @brief Composite key of a text: its key + a GUID computed from it (always the same for the same key)
 */
QString M1MidPlane::TEIInterface::compositeTextKey(const QString& p_bare_key){
    return p_bare_key + "_" + QUuid::createUuidV5(g_guid_namespace, "text|" + p_bare_key).toString(QUuid::WithoutBraces);
}

/**
 * @brief Composite key of a work (see compositeTextKey())
 */
QString M1MidPlane::TEIInterface::compositeWorkKey(const QString& p_bare_key){
    return p_bare_key + "_" + QUuid::createUuidV5(g_guid_namespace, "work|" + p_bare_key).toString(QUuid::WithoutBraces);
}

/**
 * @brief Gives a key to a text created in m1: "m1_text_<ItemID>" + a random GUID
 */
void M1MidPlane::TEIInterface::setNewTextKey(M1Store::Item_lv2* p_text){
    p_text->setFieldEdge(QString("m1_text_%1_%2").arg(p_text->item_id()).arg(QUuid::createUuid().toString(QUuid::WithoutBraces)), M1Env::TEI_XMLID_ATTR_SIID);
}

/**
 * @brief Gives a key to a work created in m1: "m1_work_<ItemID>" + a random GUID
 */
void M1MidPlane::TEIInterface::setNewWorkKey(M1Store::Item_lv2* p_work){
    p_work->setFieldEdge(QString("m1_work_%1_%2").arg(p_work->item_id()).arg(QUuid::createUuid().toString(QUuid::WithoutBraces)), M1Env::TEI_XMLID_ATTR_SIID);
}

/**
 * @brief Data migration to graph version 4 (see g_data_migrations in gen_graph_init.py): GUIDs and composite keys
 *
 * - texts (those with a TEI body, belonging to a work or being a chat log) and works: composite key in TEXID; those without
 *   a key get "m1_text_<ItemID>" / "m1_work_<ItemID>"
 * - lexicon senses: the key of the file they come from (TEXID) becomes composite as well
 * - TEI elements taking one: GUID computed from their content (TEIID). A former readable @xml:id stays in TEXID, unused
 * - <name>, <term>, <author>: @xml:id (TEXID) replaced by a @ref (TEREF)
 *
 * Runs before the start of the archive session and before Interp::init(): Interps must not be used here. Idempotent
 */
void M1MidPlane::TEIInterface::migrateToGuids(){
    auto l_instances = [](const M1Env::SpecialItemID p_type){
        QList<M1Store::Item_lv2*> l_ret;
        for(M1Store::Item_lv2_iterator l_it = M1Store::Item_lv2::getExisting(p_type)->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)) l_ret.append(l_it.at()->getTarget_lv2());
        return l_ret;
    };
    printf("Upgrading the TEI texts to graph version 4 ...\n");
    fflush(stdout);
    int l_texts = 0, l_works = 0, l_guids = 0, l_refs = 0;

    for(M1Store::Item_lv2* l_work : l_instances(M1Env::WORKS_SIID)){
        const QString l_key = l_work->getField(M1Env::TEI_XMLID_ATTR_SIID);
        if(isCompositeKey(l_key)) continue;
        l_work->setFieldEdge(compositeWorkKey(l_key.isEmpty() ? QString("m1_work_%1").arg(l_work->item_id()) : l_key), M1Env::TEI_XMLID_ATTR_SIID);
        l_works++;
    }
    for(M1Store::Item_lv2* l_sense : l_instances(M1Env::LEXICON_SENSE_SIID)){
        const QString l_key = l_sense->getField(M1Env::TEI_XMLID_ATTR_SIID);
        if(l_key.length() > 0 && !isCompositeKey(l_key)) l_sense->setFieldEdge(compositeTextKey(l_key), M1Env::TEI_XMLID_ATTR_SIID);
    }

    QSet<M1Env::ItemID> l_seen;
    for(M1Store::Item_lv2* l_text : l_instances(M1Env::TEXT_SIID)){
        const QList<M1Store::Item_lv2*> l_top = bodyChildren(l_text);
        if(l_top.isEmpty() && workOf(l_text) == nullptr && !l_text->isOfType(M1Env::AICHAT_LOG_SIID)) continue;
        QString l_key = l_text->getField(M1Env::TEI_XMLID_ATTR_SIID);
        if(l_key.isEmpty()) l_key = QString("m1_text_%1").arg(l_text->item_id());
        if(!isCompositeKey(l_key)){
            l_text->setFieldEdge(compositeTextKey(l_key), M1Env::TEI_XMLID_ATTR_SIID);
            l_texts++;
        }
        l_key = bareKey(l_key);

        // (tag, content) --> number of elements met so far
        QHash<QString, int> l_occurrences;
        std::function<void(const BodyNode&)> l_visit = [&](const BodyNode& p_node){
            if(l_seen.contains(p_node.m_item->item_id())) return;
            l_seen.insert(p_node.m_item->item_id());
            if(isGuidTag(p_node.m_tag)){
                // counted even if the GUID exists (interrupted migration): same numbers as in the first run
                const int l_n = p_node.m_generated_head ? 0 : ++l_occurrences[(p_node.m_tag == "q" ? QString("quote") : p_node.m_tag) + "|" + p_node.m_content];
                if(p_node.m_item->getField(M1Env::TEI_GUID_SIID).isEmpty()){
                    if(p_node.m_generated_head) setNewGuid(p_node.m_item);
                    else{
                        p_node.m_item->setFieldEdge(contentGuid(l_key, p_node.m_tag, p_node.m_content, l_n), M1Env::TEI_GUID_SIID);
                        l_guids++;
                    }
                }
            }
            else if(p_node.m_is_chunk && isKeyedTag(p_node.m_tag)){
                const QString l_id = p_node.m_item->getField(M1Env::TEI_XMLID_ATTR_SIID);
                if(l_id.length() > 0){
                    p_node.m_item->setFieldEdge("#" + l_id, M1Env::TEI_REF_ATTR_SIID);
                    p_node.m_item->getFieldEdge(M1Env::TEI_XMLID_ATTR_SIID)->unlinkEdge();
                    l_refs++;
                }
            }
            for(const BodyNode& l_child : p_node.m_children) l_visit(l_child);
        };
        for(M1Store::Item_lv2* l_child : l_top) l_visit(readBody(l_child));
    }
    printf("Graph version 4: %d work key(s) and %d text key(s) made composite, %d GUID(s) added, %d @xml:id turned into @ref\n",
           l_works, l_texts, l_guids, l_refs);
    fflush(stdout);
}

/// an element of a TEI file, with the position of its start tag (see TEIInterface::completeGuids())
struct FileElement{
    QString m_tag;
    QString m_xml_id;
    QString m_type;
    QString m_url;                  ///< <graphic>
    QString m_text;                 ///< text, sub-elements included
    qsizetype m_start = 0;          ///< of the start tag
    qsizetype m_end = 0;            ///< following the '>' of the start tag
    int m_parent = -1;
};

/// positions (start, end) of the start tags of an XML document, in document order
static QList<std::pair<qsizetype, qsizetype>> startTagPositions(const QString& p_xml){
    QList<std::pair<qsizetype, qsizetype>> l_ret;
    auto l_after = [&p_xml](const QString& p_mark, qsizetype p_from){
        const qsizetype l_found = p_xml.indexOf(p_mark, p_from);
        return l_found < 0 ? p_xml.length() : l_found + p_mark.length();
    };
    qsizetype l_pos = 0;
    while((l_pos = p_xml.indexOf('<', l_pos)) >= 0){
        const QStringView l_rest = QStringView(p_xml).mid(l_pos);
        if(l_rest.startsWith(QString("<!--"))) l_pos = l_after("-->", l_pos + 4);
        else if(l_rest.startsWith(QString("<![CDATA["))) l_pos = l_after("]]>", l_pos);
        else if(l_rest.startsWith(QString("<?"))) l_pos = l_after("?>", l_pos);
        else if(l_rest.startsWith(QString("</"))) l_pos = l_after(">", l_pos);
        else{
            // start tag or <!DOCTYPE ...> ('>' is allowed in the quoted values and in the [...] of the latter)
            const bool l_doctype = l_rest.startsWith(QString("<!"));
            const qsizetype l_start = l_pos;
            QChar l_quote;
            int l_brackets = 0;
            for(l_pos++; l_pos < p_xml.length(); l_pos++){
                const QChar l_c = p_xml.at(l_pos);
                if(!l_quote.isNull()){
                    if(l_c == l_quote) l_quote = QChar();
                }
                else if(l_c == '"' || l_c == '\'') l_quote = l_c;
                else if(l_doctype && l_c == '[') l_brackets++;
                else if(l_doctype && l_c == ']') l_brackets--;
                else if(l_c == '>' && l_brackets == 0) break;
            }
            l_pos++;
            if(!l_doctype) l_ret.append({l_start, l_pos});
        }
    }
    return l_ret;
}

/// a start tag with this @xml:id (replaced if there is one already), the rest being unchanged
static QString withXmlId(QString p_start_tag, const QString& p_xml_id){
    static const QRegularExpression ls_re_id("\\s+xml:id\\s*=\\s*(\"[^\"]*\"|'[^']*')");
    static const QRegularExpression ls_re_end("\\s*/?>$");
    const QString l_attribute = QString(" xml:id=\"%1\"").arg(p_xml_id.toHtmlEscaped());
    const QRegularExpressionMatch l_m = ls_re_id.match(p_start_tag);
    if(l_m.hasMatch()) return p_start_tag.replace(l_m.capturedStart(), l_m.capturedLength(), l_attribute);
    return p_start_tag.insert(ls_re_end.match(p_start_tag).capturedStart(), l_attribute);
}

/**
 * @brief Adds the missing GUIDs to a TEI document: same results as update_tei_ids.py, which also converts the keys of the
 * <name>, <term> and <author> elements (not done here)
 *
 * - text and work <title>: a key without GUID gets one; a missing key is made from the title (see generatedTermKey())
 * - elements having a GUID (see isGuidTag()): @xml:id = "_" + GUID if they have none, computed from their content
 *
 * What is already there is never changed, nor is the rest of the document (layout, comments, ...). An @xml:id of another
 * form on an element which must have a GUID is left as is: preScan() reports it.
 *
 * @param p_xml the document, modified
 * @param p_error receives the reason of a failure (the document is then unchanged)
 * @return the number of @xml:id added or completed, -1 on failure
 */
int M1MidPlane::TEIInterface::completeGuids(QString& p_xml, QString& p_error){
    const QList<std::pair<qsizetype, qsizetype>> l_positions = startTagPositions(p_xml);
    QList<FileElement> l_elements;
    QList<int> l_open;
    // elements: first text <title>, first <monogr>/<title>; same choice as preScan()
    int l_text_title = -1, l_work_title = -1, l_monogr = -1;
    int l_header_depth = 0, l_list_depth = 0, l_monogr_depth = 0, l_text_depth = 0;
    QList<int> l_guid_elements;

    QXmlStreamReader l_reader(p_xml);
    while(!l_reader.atEnd()){
        const QXmlStreamReader::TokenType l_tt = l_reader.readNext();
        if(l_tt == QXmlStreamReader::StartElement){
            const int l_index = l_elements.size();
            // e.g. elements coming from an entity: no start tag of their own
            const QString l_opening = "<" + l_reader.qualifiedName().toString();
            if(l_index >= l_positions.size() || QStringView(p_xml).mid(l_positions[l_index].first, l_opening.length()) != l_opening){
                p_error = QString("line %1: position of <%2> not found").arg(l_reader.lineNumber()).arg(l_reader.name().toString());
                return -1;
            }
            FileElement l_e;
            l_e.m_tag = l_reader.name().toString();
            l_e.m_xml_id = l_reader.attributes().value("xml:id").toString().trimmed();
            l_e.m_type = l_reader.attributes().value("type").toString();
            l_e.m_url = l_reader.attributes().value("url").toString();
            l_e.m_start = l_positions[l_index].first;
            l_e.m_end = l_positions[l_index].second;
            l_e.m_parent = l_open.isEmpty() ? -1 : l_open.last();

            if(l_header_depth > 0){
                if(l_e.m_tag == "title" && l_list_depth == 0){
                    if(l_monogr_depth > 0){
                        if(l_work_title < 0 && l_e.m_parent == l_monogr) l_work_title = l_index;
                    }
                    else if(l_text_title < 0 && (l_e.m_type.isEmpty() || l_e.m_type == "main")) l_text_title = l_index;
                }
                if(l_e.m_tag == "monogr" && l_list_depth == 0 && l_monogr < 0) l_monogr = l_index;
            }
            if(l_text_depth > 0 && isGuidTag(l_e.m_tag)) l_guid_elements.append(l_index);

            if(l_e.m_tag == "teiHeader") l_header_depth++;
            else if(l_e.m_tag == "text") l_text_depth++;
            else if(l_e.m_tag == "monogr") l_monogr_depth++;
            if(l_e.m_tag.startsWith("list")) l_list_depth++;
            l_open.append(l_index);
            l_elements.append(l_e);
        }
        else if(l_tt == QXmlStreamReader::EndElement){
            const FileElement& l_e = l_elements[l_open.takeLast()];
            if(l_e.m_tag == "teiHeader") l_header_depth--;
            else if(l_e.m_tag == "text") l_text_depth--;
            else if(l_e.m_tag == "monogr") l_monogr_depth--;
            if(l_e.m_tag.startsWith("list")) l_list_depth--;
            if(l_e.m_parent >= 0) l_elements[l_e.m_parent].m_text += l_e.m_text;
        }
        else if(l_tt == QXmlStreamReader::Characters && !l_open.isEmpty())
            l_elements[l_open.last()].m_text += l_reader.text();
    }
    if(l_reader.hasError()){
        p_error = QString("XML error line %1: %2").arg(l_reader.lineNumber()).arg(l_reader.errorString());
        return -1;
    }
    if(l_text_title < 0){
        p_error = "no text <title> in the header";
        return -1;
    }

    QMap<int, QString> l_new_ids;       // element --> @xml:id, in document order
    auto l_title_key = [&l_elements, &l_new_ids](int p_title, bool p_is_text){
        const FileElement& l_title = l_elements[p_title];
        const QString l_key = l_title.m_xml_id.isEmpty() ? generatedTermKey(l_title.m_text) : l_title.m_xml_id;
        if(!l_key.isEmpty() && !isCompositeKey(l_key)) l_new_ids[p_title] = p_is_text ? compositeTextKey(l_key) : compositeWorkKey(l_key);
        return bareKey(l_key);
    };
    const QString l_text_key = l_title_key(l_text_title, true);
    if(l_text_key.isEmpty()){
        p_error = "the text <title> has neither a key nor a text to make one from";
        return -1;
    }
    if(l_work_title >= 0) l_title_key(l_work_title, false);

    // GUIDs of the text. An element edited after it got its GUID keeps it: it may be that of its former content
    QSet<QString> l_used;
    for(const int l_i : std::as_const(l_guid_elements)) l_used.insert(guidFromXmlId(l_elements[l_i].m_xml_id));
    // <figure>: the @url of its first <graphic> counts
    QHash<int, QString> l_urls;
    for(const FileElement& l_e : std::as_const(l_elements))
        if(l_e.m_tag == "graphic" && !l_urls.contains(l_e.m_parent)) l_urls[l_e.m_parent] = l_e.m_url;
    QHash<QString, int> l_occurrences;
    for(const int l_i : std::as_const(l_guid_elements)){
        const FileElement& l_e = l_elements[l_i];
        QString l_content = l_e.m_tag == "div" && l_e.m_type == "lexicon" ? QString("lexicon") : lettersAndDigits(l_e.m_text);
        if(l_e.m_tag == "figure") l_content.prepend(lettersAndDigits(l_urls.value(l_i)));
        const int l_n = ++l_occurrences[(l_e.m_tag == "q" ? QString("quote") : l_e.m_tag) + "|" + l_content];
        if(!l_e.m_xml_id.isEmpty()) continue;
        QString l_guid = contentGuid(l_text_key, l_e.m_tag, l_content, l_n);
        while(l_used.contains(l_guid)) l_guid = QUuid::createUuid().toString(QUuid::WithoutBraces);
        l_used.insert(l_guid);
        l_new_ids[l_i] = "_" + l_guid;
    }

    QString l_ret;
    qsizetype l_pos = 0;
    for(auto l_it = l_new_ids.cbegin(); l_it != l_new_ids.cend(); ++l_it){
        const FileElement& l_e = l_elements[l_it.key()];
        l_ret += QStringView(p_xml).mid(l_pos, l_e.m_start - l_pos);
        l_ret += withXmlId(p_xml.mid(l_e.m_start, l_e.m_end - l_e.m_start), l_it.value());
        l_pos = l_e.m_end;
    }
    l_ret += QStringView(p_xml).mid(l_pos);
    p_xml = l_ret;
    return l_new_ids.size();
}

/// content of a UTF-8 file, exactly as it is (no end of line conversion). false on failure
static bool readUtf8File(const QString& p_file_path, QString& p_content, QString& p_error){
    QFile l_file(p_file_path);
    if(!l_file.open(QIODevice::ReadOnly)){
        p_error = l_file.errorString();
        return false;
    }
    const QByteArray l_bytes = l_file.readAll();
    // (not QString::fromUtf8(), which drops the byte order mark)
    QStringDecoder l_decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    p_content = l_decoder(l_bytes);
    if(l_decoder.hasError() || p_content.toUtf8() != l_bytes){
        p_error = "not in UTF-8";
        return false;
    }
    return true;
}

/**
 * @brief Number of GUIDs missing in a TEI file (see completeGuids()). Nothing is written
 * @return 0 if none is missing, or if the file cannot be read or is not valid (the import then reports why)
 */
int M1MidPlane::TEIInterface::countMissingGuids(const QString& p_file_path){
    QString l_xml, l_error;
    if(!readUtf8File(p_file_path, l_xml, l_error)) return 0;
    return std::max(0, completeGuids(l_xml, l_error));
}

/**
 * @brief Adds the missing GUIDs to a TEI file (see completeGuids()), so that the file and the graph have the same ones
 *
 * The file is only replaced if everything was written.
 *
 * @param p_file_path the file
 * @param p_error receives the reason of a failure (the file is then unchanged)
 * @return true on success
 */
bool M1MidPlane::TEIInterface::supplyMissingGuids(const QString& p_file_path, QString& p_error){
    QString l_xml;
    if(!readUtf8File(p_file_path, l_xml, p_error)) return false;
    if(completeGuids(l_xml, p_error) < 0) return false;
    QSaveFile l_file(p_file_path);
    if(!l_file.open(QIODevice::WriteOnly) || l_file.write(l_xml.toUtf8()) < 0 || !l_file.commit()){
        p_error = l_file.errorString();
        return false;
    }
    return true;
}
