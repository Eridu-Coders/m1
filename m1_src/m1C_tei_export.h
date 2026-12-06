#ifndef M1C_TEI_EXPORT_H
#define M1C_TEI_EXPORT_H

#include <QString>
#include <QList>
#include <QPair>
#include <QSet>
#include <QStringList>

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
 * The "Question:" / "Answer:" heading the importer generates in <div type="question"> / <div type="answer"> is left out
 * (it is generated again on re-import).
 *
 * Whole files (textFile(), workLexiconFiles()): the layout the importer reads (see TEIInterface::loadTeiGeneric()):
 * - a text: header (titles with the @xml:id of the text, author, <monogr> of its work with the work's authors, header
 *   lists defining the keys of the text: <listPerson> for the entries owning a Person, <list type="category"> for the
 *   others), then its body;
 * - the lexicon of a work: lexicon-only files (body = one <div type="lexicon">), one per source of the senses (their
 *   TEXID field), so that re-importing them gives back the same provenance.
 * Re-import a work: its texts first, then its lexicon files (the senses go to entries created by the texts).
 *
 * Not exported: user highlights (m1 annotations, not TEI), occurrence order, persons not tied to a lexicon entry.
 *
 * Also used for the requests of the AI chats (example cycle, conversation history, context lexicon, see lexiconEntry()).
 */
class TEIExport{
public:
    static bool isTeiNode(const M1Store::Item_lv2* p_node);
    static QList<M1Store::Item_lv2*> children(const M1Store::Item_lv2* p_node);
    static QString element(const M1Store::Item_lv2* p_node, const int p_indent = 0);
    static QString textBody(const M1Store::Item_lv2* p_text, const int p_indent = 0);
    static QString textContent(const M1Store::Item_lv2* p_text, const int p_indent = 0);

    // lexicon
    static QString entryCategory(const M1Store::Item_lv2* p_entry);
    static M1Store::Item_lv2* entryPerson(const M1Store::Item_lv2* p_entry);
    static QString lexiconEntry(const M1Store::Item_lv2* p_entry, const int p_n, const QString* p_source = nullptr);
    static QList<M1Store::Item_lv2*> textEntries(const M1Store::Item_lv2* p_text);

    // whole files
    static QList<M1Store::Item_lv2*> workTexts(const M1Store::Item_lv2* p_work);
    static QString textFile(M1Store::Item_lv2* p_text, QStringList& p_warnings);
    static QList<QPair<QString, QString>> workLexiconFiles(const M1Store::Item_lv2* p_work);
private:
    static QString monogr(const M1Store::Item_lv2* p_work, const int p_indent);
    static QString headerLists(const QList<M1Store::Item_lv2*>& p_entries, const int p_indent);
    static QString persName(const M1Store::Item_lv2* p_person, const QString& p_attributes);
    static void collectEntries(const M1Store::Item_lv2* p_node, QList<M1Store::Item_lv2*>& p_entries, QSet<unsigned long long>& p_ids);
    static bool isBlock(const M1Store::Item_lv2* p_node);
    static bool isStructural(const M1Store::Item_lv2* p_node);
    static bool isGeneratedHeading(const M1Store::Item_lv2* p_parent, const M1Store::Item_lv2* p_child);
    static QString attributes(const M1Store::Item_lv2* p_node);
    static QString content(const M1Store::Item_lv2* p_node, const int p_indent);
    static QString chunk(const M1Store::Item_lv2* p_chunk, const int p_indent);
};

} // namespace M1MidPlane

#endif // M1C_TEI_EXPORT_H
