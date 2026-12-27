#include "m1C_tei_interface.h"
#include "m1A_constants.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"

#include <QHash>
#include <QSet>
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
