#ifndef M1C_TEI_EXPORT_H
#define M1C_TEI_EXPORT_H

#include <QString>
#include <QList>

namespace M1Store{
class Item_lv2;
}

namespace M1MidPlane{


/**
 * @brief Graph --> TEI XML: the reverse of the body part of TEIInterface::loadTeiInternal()
 *
 * Exports a TEI node (<div>, <p>, block <quote>, <list>, <item>, <table>, <row>, <cell>, <figure>, <eg> or chunk) and
 * its whole subtree, so that re-importing the result rebuilds the same structure: tag names and attributes from the
 * TETAG / TETYP / TEINA / ... fields, inline spacing and glued punctuation from the PCTLF / PCTRT fields of the chunks.
 *
 * Not exported: lexicon entries, persons, occurrences, user highlights, header. The "Question:" / "Answer:" heading
 * the importer generates in <div type="question"> / <div type="answer"> is left out (it is generated again on re-import).
 *
 * Used for the requests of the AI chats (example cycle, conversation history). Meant to become the stand-alone TEI
 * exporter later (header, lexicon, ...).
 */
class TEIExport{
public:
    static bool isTeiNode(const M1Store::Item_lv2* p_node);
    static QList<M1Store::Item_lv2*> children(const M1Store::Item_lv2* p_node);
    static QString element(const M1Store::Item_lv2* p_node, const int p_indent = 0);
    static QString textBody(const M1Store::Item_lv2* p_text, const int p_indent = 0);
private:
    static bool isBlock(const M1Store::Item_lv2* p_node);
    static bool isStructural(const M1Store::Item_lv2* p_node);
    static bool isGeneratedHeading(const M1Store::Item_lv2* p_parent, const M1Store::Item_lv2* p_child);
    static QString attributes(const M1Store::Item_lv2* p_node);
    static QString content(const M1Store::Item_lv2* p_node, const int p_indent);
    static QString chunk(const M1Store::Item_lv2* p_chunk, const int p_indent);
};

} // namespace M1MidPlane

#endif // M1C_TEI_EXPORT_H
