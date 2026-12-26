#ifndef M1C_TEI_ACTIONS_H
#define M1C_TEI_ACTIONS_H

#include <QString>
#include <QStringList>

namespace M1Store{ class Item_lv2; }
namespace M1UI{ class TreeDisplay; class MainWindow; }

namespace M1MidPlane{

/**
 * @brief Context menu actions of the TEI data (creation of works, texts, <div>s and <p>s, authors, TEI file import and export)
 *
 * Offered by the TEI Interps (WorkInterp, TextInterp, TEI_DivInterp, see their addContextActions()) and, for the actions
 * that apply to non-TEI vertices ("Create New Work", "Import TEI XML Text"), registered at startup by init() (see
 * Interp::registerContextActions()). Each action opens its own Transaction(s), then refreshes the main window.
 */
namespace TEIActions{
    void init();
    bool isTeiNode(const M1Store::Item_lv2* p_vertex);
    void createEmptyText(M1Store::Item_lv2* p_work, const QString& p_title, const QString& p_head, bool p_with_para);
    void createDiv(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree);
    void createParagraph(M1Store::Item_lv2* p_div, M1UI::TreeDisplay* p_tree);
    void createWork(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree);
    void createText(M1Store::Item_lv2* p_work, M1UI::TreeDisplay* p_tree);
    void addWorkAuthor(M1Store::Item_lv2* p_work, M1UI::TreeDisplay* p_tree);
    void createEntryOrg(M1Store::Item_lv2* p_entry, M1UI::TreeDisplay* p_tree);
    void importTeiText(M1Store::Item_lv2* p_folder, M1UI::TreeDisplay* p_tree);
    void importTeiFiles(M1Store::Item_lv2* p_folder, const QStringList& p_files, M1UI::MainWindow* p_main_window);
    QString fileNameOf(const QString& p_label);
    void exportText(M1Store::Item_lv2* p_text, M1UI::TreeDisplay* p_tree);
    void exportWork(M1Store::Item_lv2* p_work, const bool p_with_lexicon, M1UI::TreeDisplay* p_tree);
}

} // namespace M1MidPlane

#endif // M1C_TEI_ACTIONS_H
