#include "m1C_tei_actions.h"
#include "m1C_tei_interface.h"
#include "m1C_interp.h"
#include "m1D_tree_display.h"
#include "m1D_main_window.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1B_archive.h"

#include <QMenu>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QListWidget>
#include <QFileDialog>
#include <QCollator>
#include <QFileInfo>
#include <QApplication>
#include <QStatusBar>
#include <QRegularExpression>
#include <QFile>
#include <QDir>
#include <QSaveFile>

Q_LOGGING_CATEGORY(g_cat_tei_actions, "interp.tei_actions")

/**
 * @brief M1MidPlane::TEIActions::init - registers the TEI actions that apply to non-TEI vertices (see
 * Interp::registerContextActions()): "Create New Work" on any vertex outside TEI data, "Import TEI XML Text" on folders
 */
void M1MidPlane::TEIActions::init(){
    Interp::registerContextActions([](QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree){
        M1Store::Item_lv2* l_target = p_interp->myself();
        if(!l_target->isFullVertex() || isTeiNode(l_target)) return;
        QObject::connect(p_menu.addAction("Create New Work"), &QAction::triggered, p_tree, [l_target, p_tree](){createWork(l_target, p_tree);});
    });
    Interp::registerContextActions([](QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree){
        M1Store::Item_lv2* l_target = p_interp->myself();
        if(!l_target->isFullVertex() || !l_target->isOfType(M1Env::FOLDER_SIID)) return;
        // as the -t option, the Works placed under the folder
        QObject::connect(p_menu.addAction("Import TEI XML Text"), &QAction::triggered, p_tree, [l_target, p_tree](){importTeiText(l_target, p_tree);});
    });
}

/**
 * @brief M1MidPlane::WorkInterp::addContextActions - "Create New Text", "Add Author", "Export TEI XML", "Export TEI XML with Lexicon"
 */
void M1MidPlane::WorkInterp::addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_work = m_myself;
    QObject::connect(p_menu.addAction("Create New Text"), &QAction::triggered, p_tree, [l_work, p_tree](){TEIActions::createText(l_work, p_tree);});
    QObject::connect(p_menu.addAction("Add Author"), &QAction::triggered, p_tree, [l_work, p_tree](){TEIActions::addWorkAuthor(l_work, p_tree);});
    QObject::connect(p_menu.addAction("Export TEI XML"), &QAction::triggered, p_tree, [l_work, p_tree](){TEIActions::exportWork(l_work, false, p_tree);});
    QObject::connect(p_menu.addAction("Export TEI XML with Lexicon"), &QAction::triggered, p_tree, [l_work, p_tree](){TEIActions::exportWork(l_work, true, p_tree);});
}

/**
 * @brief M1MidPlane::TextInterp::addContextActions - "Add New <div>", "Export TEI XML"
 */
void M1MidPlane::TextInterp::addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_text = m_myself;
    QObject::connect(p_menu.addAction("Add New <div>"), &QAction::triggered, p_tree, [l_text, p_tree](){TEIActions::createDiv(l_text, p_tree);});
    QObject::connect(p_menu.addAction("Export TEI XML"), &QAction::triggered, p_tree, [l_text, p_tree](){TEIActions::exportText(l_text, p_tree);});
}

/**
 * @brief M1MidPlane::TEI_DivInterp::addContextActions - "Add New <div>", "Create <p>"
 */
void M1MidPlane::TEI_DivInterp::addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_div = m_myself;
    QObject::connect(p_menu.addAction("Add New <div>"), &QAction::triggered, p_tree, [l_div, p_tree](){TEIActions::createDiv(l_div, p_tree);});
    QObject::connect(p_menu.addAction("Create <p>"), &QAction::triggered, p_tree, [l_div, p_tree](){TEIActions::createParagraph(l_div, p_tree);});
}

/**
 * @brief M1MidPlane::LexiconEntryInterp::addContextActions - "Create Organization" on an entry of the "people" category that has
 * no organization node (imported before these nodes existed)
 */
void M1MidPlane::LexiconEntryInterp::addContextActions(QMenu& p_menu, M1UI::TreeDisplay* p_tree){
    if(category() != TEIInterface::orgCategory() || ownedOfType(M1Env::ORG_TYPE_SIID) != nullptr) return;
    M1Store::Item_lv2* l_entry = m_myself;
    QObject::connect(p_menu.addAction("Create Organization"), &QAction::triggered, p_tree, [l_entry, p_tree](){TEIActions::createEntryOrg(l_entry, p_tree);});
}

/**
 * @brief M1MidPlane::TEIActions::createEntryOrg - context menu "Create Organization" on a lexicon entry: attaches the
 * organization having the key of the entry, created with the lemma of the entry as its name if there is none
 */
void M1MidPlane::TEIActions::createEntryOrg(M1Store::Item_lv2* p_entry, M1UI::TreeDisplay* p_tree){
    const auto l_entry = std::dynamic_pointer_cast<LexiconEntryInterp>(Interp::getInterp(p_entry));
    if(l_entry == nullptr) return;
    const QString l_key = p_entry->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
    if(l_key.isEmpty()){
        QMessageBox::warning(p_tree, "Create Organization", "This lexicon entry has no key.");
        return;
    }
    {
        M1Store::Transaction l_archive_tx("Create organization");
        M1Store::Item_lv2* l_org = TEIInterface::existingOrg(l_key);
        if(l_org == nullptr){
            OrgTEI l_data;
            l_data.m_names.append(OrgNameTEI{l_entry->lemma(), QString(), QString()});
            l_org = TEIInterface::createOrg(l_key, l_data);
        }
        TEIInterface::attachOrg(p_entry, l_org);
    }
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::createDiv - context menu "Add New <div>" on a text or a <div>
 *
 * The new <div> is added at the bottom of its parent, with the same structure as the TEI importer produces
 * (TEIInterface::create_div() / create_chunk()): <div> vertex (@type, @n fields) owning a <head> chunk which
 * owns a Characters chunk holding the heading text, optionally ("Create First Paragraph" box) followed by a <p>
 * owning a "New Chunk" Characters chunk.
 * @type: "chapter" under a text, "section" under a chapter,
 * "subsection" further down
 */
void M1MidPlane::TEIActions::createDiv(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_parent = p_parent;
    if(l_parent == nullptr) return;

    QString l_type;
    if(l_parent->isOfType(M1Env::TEXT_SIID)) l_type = "chapter";
    else if(l_parent->isOfType(M1Env::TEXT_DIV_SIID))
        l_type = l_parent->getField(M1Env::TEI_TYPE_ATTR_SIID) == "chapter" ? "section" : "subsection";
    else return;

    // default @n: number of the existing (live) <div> children + 1
    int l_div_count = 0;
    for(M1Store::Item_lv2_iterator l_it = l_parent->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_DIV_SIID))
            l_div_count++;

    // form: @n + heading
    QDialog l_dialog(p_tree);
    l_dialog.setWindowTitle(QString("New <div type=\"%1\">").arg(l_type));
    QFormLayout* l_form = new QFormLayout(&l_dialog);
    QLabel* l_parent_label = new QLabel(&l_dialog);
    l_parent_label->setTextFormat(Qt::PlainText);
    l_parent_label->setText(QString(l_parent->text()));
    l_form->addRow("Parent:", l_parent_label);
    l_form->addRow("@type:", new QLabel(l_type, &l_dialog));
    QSpinBox* l_n = new QSpinBox(&l_dialog);
    l_n->setRange(1, 999);
    l_n->setValue(std::min(999, l_div_count + 1));
    l_form->addRow("@n:", l_n);
    QLineEdit* l_heading = new QLineEdit(&l_dialog);
    l_heading->setMinimumWidth(400);
    l_form->addRow("Heading:", l_heading);
    QCheckBox* l_with_para = new QCheckBox("Create First Paragraph", &l_dialog);
    l_with_para->setChecked(true);
    l_form->addRow(l_with_para);
    QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
    QPushButton* l_create = l_buttons->addButton("Create", QDialogButtonBox::AcceptRole);
    l_create->setDefault(true);
    l_create->setEnabled(false);
    l_form->addRow(l_buttons);
    QObject::connect(l_heading, &QLineEdit::textChanged, l_create, [l_create](const QString& p_text){ l_create->setEnabled(!p_text.trimmed().isEmpty()); });
    QObject::connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    QObject::connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_heading->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_div_n = QString::number(l_n->value());
    const QString l_heading_text = l_heading->text().trimmed();
    const bool l_create_para = l_with_para->isChecked();
    if(l_heading_text.isEmpty()) return;
    qCDebug(g_cat_tei_actions) << "New <div>" << l_type << l_div_n << l_heading_text << "under" << l_parent->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New <div> %1 %2").arg(l_type).arg(l_div_n));

        // <div>
        M1Store::Item_lv2* l_div = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, QString("type=[%1] n=%2").arg(l_type).arg(l_div_n));
        l_div->setType(M1Env::TEXT_DIV_SIID);
        TEIInterface::setNewGuid(l_div);
        l_parent->linkTo(l_div, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        l_div->setFieldEdge(l_type, M1Env::TEI_TYPE_ATTR_SIID);
        l_div->setFieldEdge(l_div_n, M1Env::TEI_N_ATTR_SIID);

        // <head>
        M1Store::Item_lv2* l_head = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Heading");
        l_head->setType(M1Env::TEXT_CHUNK_SIID);
        l_head->setFieldEdge("head", M1Env::TEI_TAG_NAME_SIID);
        TEIInterface::setNewGuid(l_head);
        l_div->linkTo(l_head, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

        // heading text
        M1Store::Item_lv2* l_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_heading_text);
        l_chars->setType(M1Env::TEXT_CHUNK_SIID);
        l_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
        l_head->linkTo(l_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

        // optional first <p>, holding a "New Chunk" Characters chunk
        if(l_create_para){
            M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Paragraph 1");
            l_para->setType(M1Env::TEXT_PARA_SIID);
            TEIInterface::setNewGuid(l_para);
            l_div->linkTo(l_para, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

            M1Store::Item_lv2* l_para_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "New Chunk");
            l_para_chars->setType(M1Env::TEXT_CHUNK_SIID);
            l_para_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
            l_para->linkTo(l_para_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        }
    }
    // full refresh: the parent's Interp (child list) is cached
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::createParagraph - context menu "Create <p>" on a <div>
 *
 * The new <p> is added at the bottom of the <div>, with the same structure as the TEI importer produces
 * (TEIInterface::create_paragraph_quote() / create_chunk()): <p> vertex owning a single Characters chunk
 * reading "[New Paragraph]"
 */
void M1MidPlane::TEIActions::createParagraph(M1Store::Item_lv2* p_div, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_div = p_div;
    if(l_div == nullptr || !l_div->isOfType(M1Env::TEXT_DIV_SIID)) return;

    // label "Paragraph <k>": k = number of the existing (live) <p> children + 1
    int l_p_count = 0;
    for(M1Store::Item_lv2_iterator l_it = l_div->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_PARA_SIID))
            l_p_count++;

    qCDebug(g_cat_tei_actions) << "New <p> under" << l_div->dbgShort();
    {
        M1Store::Transaction l_archive_tx("New <p>");

        M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, QString("Paragraph %1").arg(l_p_count + 1));
        l_para->setType(M1Env::TEXT_PARA_SIID);
        TEIInterface::setNewGuid(l_para);
        l_div->linkTo(l_para, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

        M1Store::Item_lv2* l_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "[New Paragraph]");
        l_chars->setType(M1Env::TEXT_CHUNK_SIID);
        l_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
        l_para->linkTo(l_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    }
    // full refresh: the <div>'s Interp (child list) is cached
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::isTeiNode - true if the vertex is part of a TEI work (work, subtitle, text, div, p, chunk, ..., lexicon folder/entry/sense)
 */
bool M1MidPlane::TEIActions::isTeiNode(const M1Store::Item_lv2* p_vertex){
    if(p_vertex == nullptr || !p_vertex->isFullVertex()) return false;
    static const QList<M1Env::SpecialItemID*> ls_tei_types{
        &M1Env::WORKS_SIID, &M1Env::SUBTITLE_SIID, &M1Env::TEXT_SIID, &M1Env::TEXT_DIV_SIID, &M1Env::TEXT_PARA_SIID,
        &M1Env::TEXT_CHUNK_SIID, &M1Env::TEXT_TABLE_SIID, &M1Env::TEXT_ROW_SIID, &M1Env::TEXT_CELL_SIID,
        &M1Env::TEXT_FIGURE_SIID, &M1Env::TEXT_QUOTE_SIID, &M1Env::TEXT_EG_SIID, &M1Env::TEXT_LIST_SIID, &M1Env::TEXT_ITEM_SIID,
        &M1Env::LEXICON_ENTRY_SIID, &M1Env::LEXICON_FOLDR_SIID, &M1Env::LEXICON_SENSE_SIID};
    for(M1Env::SpecialItemID* l_type : ls_tei_types)
        if(p_vertex->isOfType(*l_type)) return true;
    return false;
}

/**
 * @brief M1MidPlane::TEIActions::createEmptyText - creates an empty TEI text belonging to a work (to be called inside a Transaction)
 *
 * Same structure as the TEI importer produces: text --BLNGS--> work (text at the bottom of the work),
 * text --OWNS--> <div type="chapter" n="1"> --OWNS--> <head> --OWNS--> Characters chunk (p_head),
 * then, if p_with_para, <div> --OWNS--> <p> --OWNS--> Characters chunk "New Chunk"
 */
void M1MidPlane::TEIActions::createEmptyText(M1Store::Item_lv2* p_work, const QString& p_title, const QString& p_head, bool p_with_para){
    using M1Store::InsertionPoint;

    // text root
    M1Store::Item_lv2* l_text = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_title);
    l_text->setType(M1Env::TEXT_SIID);
    TEIInterface::setNewTextKey(l_text);
    l_text->linkTo(p_work, M1Env::BLNGS_SIID, InsertionPoint::at_top, InsertionPoint::at_bottom);

    // <div>
    M1Store::Item_lv2* l_div = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "type=[chapter] n=1");
    l_div->setType(M1Env::TEXT_DIV_SIID);
    TEIInterface::setNewGuid(l_div);
    l_text->linkTo(l_div, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);
    l_div->setFieldEdge("chapter", M1Env::TEI_TYPE_ATTR_SIID);
    l_div->setFieldEdge("1", M1Env::TEI_N_ATTR_SIID);

    // <head>
    M1Store::Item_lv2* l_head = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Heading");
    l_head->setType(M1Env::TEXT_CHUNK_SIID);
    l_head->setFieldEdge("head", M1Env::TEI_TAG_NAME_SIID);
    TEIInterface::setNewGuid(l_head);
    l_div->linkTo(l_head, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    M1Store::Item_lv2* l_head_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_head);
    l_head_chars->setType(M1Env::TEXT_CHUNK_SIID);
    l_head_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
    l_head->linkTo(l_head_chars, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    // optional first <p>
    if(!p_with_para) return;
    M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Paragraph 1");
    l_para->setType(M1Env::TEXT_PARA_SIID);
    TEIInterface::setNewGuid(l_para);
    l_div->linkTo(l_para, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    M1Store::Item_lv2* l_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "New Chunk");
    l_chars->setType(M1Env::TEXT_CHUNK_SIID);
    l_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
    l_para->linkTo(l_chars, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);
}

/**
 * @brief adds the "text title" + "<head> title" + "Create First Paragraph" rows of the new work / new text forms
 */
static void addTextRows(QDialog* p_dialog, QFormLayout* p_form, QLineEdit** p_text_title, QLineEdit** p_head_title, QCheckBox** p_with_para){
    *p_text_title = new QLineEdit(p_dialog);
    (*p_text_title)->setMinimumWidth(400);
    p_form->addRow("Text title:", *p_text_title);
    *p_head_title = new QLineEdit(p_dialog);
    (*p_head_title)->setMinimumWidth(400);
    p_form->addRow("First div:", *p_head_title);
    *p_with_para = new QCheckBox("Create First Paragraph", p_dialog);
    (*p_with_para)->setChecked(true);
    p_form->addRow(*p_with_para);
}

/**
 * @brief M1MidPlane::TEIActions::createWork - context menu "Create New Work" on a non-TEI vertex
 *
 * Form: work title (label) + subtitle (TXTST vertex owned by the work) + "Create Empty Text" (text title + <head> title,
 * see createEmptyText()) + "Create Lexicon Folders" (same folders as the TEI importer creates, see TEIInterface::loadLexicon()).
 * The work is owned by the clicked vertex (unless it is the Works type vertex itself, which already lists it through ITO)
 */
void M1MidPlane::TEIActions::createWork(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_parent = p_parent;
    if(l_parent == nullptr || !l_parent->isFullVertex()) return;

    QDialog l_dialog(p_tree);
    l_dialog.setWindowTitle("New Work");
    QFormLayout* l_form = new QFormLayout(&l_dialog);
    QLabel* l_parent_label = new QLabel(&l_dialog);
    l_parent_label->setTextFormat(Qt::PlainText);
    l_parent_label->setText(QString(l_parent->text()));
    l_form->addRow("Parent:", l_parent_label);
    QLineEdit* l_title = new QLineEdit(&l_dialog);
    l_title->setMinimumWidth(400);
    l_form->addRow("Work title:", l_title);
    QLineEdit* l_subtitle = new QLineEdit(&l_dialog);
    l_form->addRow("Subtitle:", l_subtitle);
    QCheckBox* l_with_text = new QCheckBox("Create Empty Text", &l_dialog);
    l_form->addRow(l_with_text);
    QCheckBox* l_with_lexicon = new QCheckBox("Create Lexicon Folders", &l_dialog);
    l_form->addRow(l_with_lexicon);
    QLineEdit* l_text_title = nullptr;
    QLineEdit* l_head_title = nullptr;
    QCheckBox* l_with_para = nullptr;
    addTextRows(&l_dialog, l_form, &l_text_title, &l_head_title, &l_with_para);
    l_form->setRowVisible(l_text_title, false);
    l_form->setRowVisible(l_head_title, false);
    l_form->setRowVisible(l_with_para, false);
    QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
    QPushButton* l_create = l_buttons->addButton("Create", QDialogButtonBox::AcceptRole);
    l_create->setDefault(true);
    l_create->setEnabled(false);
    l_form->addRow(l_buttons);

    auto l_validate = [=](){
        bool l_ok = !l_title->text().trimmed().isEmpty();
        if(l_with_text->isChecked())
            l_ok = l_ok && !l_text_title->text().trimmed().isEmpty() && !l_head_title->text().trimmed().isEmpty();
        l_create->setEnabled(l_ok);
    };
    QObject::connect(l_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    QObject::connect(l_text_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    QObject::connect(l_head_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    QObject::connect(l_with_text, &QCheckBox::toggled, &l_dialog, [=, &l_dialog](bool p_checked){
        l_form->setRowVisible(l_text_title, p_checked);
        l_form->setRowVisible(l_head_title, p_checked);
        l_form->setRowVisible(l_with_para, p_checked);
        l_dialog.adjustSize();
        l_validate();
    });
    QObject::connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    QObject::connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_title->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_title_text = l_title->text().trimmed();
    const QString l_subtitle_text = l_subtitle->text().trimmed();
    const bool l_create_text = l_with_text->isChecked();
    const QString l_text_title_text = l_text_title->text().trimmed();
    const QString l_head_title_text = l_head_title->text().trimmed();
    if(l_title_text.isEmpty() || (l_create_text && (l_text_title_text.isEmpty() || l_head_title_text.isEmpty()))) return;
    qCDebug(g_cat_tei_actions) << "New work" << l_title_text << "under" << l_parent->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New work %1").arg(l_title_text));
        using M1Store::InsertionPoint;

        M1Store::Item_lv2* l_work = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_title_text);
        l_work->setType(M1Env::WORKS_SIID);
        TEIInterface::setNewWorkKey(l_work);
        if(l_parent->item_id() != M1Store::Item_lv2::getExisting(M1Env::WORKS_SIID)->item_id())
            l_parent->linkTo(l_work, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

        // lexicon folders: "Lexicon" FOLDR at the top of the work
        if(l_with_lexicon->isChecked()) TEIInterface::createLexiconFolders(l_work);

        // subtitle: right below the auto edge, i.e. above the lexicon folder
        if(!l_subtitle_text.isEmpty()){
            M1Store::Item_lv2* l_sub = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_subtitle_text);
            l_sub->setType(M1Env::SUBTITLE_SIID);
            // descending edge (OWNS) below the auto edge of the work, ascending one (BLNGS) above that of the subtitle
            l_work->linkTo(l_sub, M1Env::OWNS_SIID, InsertionPoint::below_auto, InsertionPoint::at_top);
        }

        if(l_create_text) createEmptyText(l_work, l_text_title_text, l_head_title_text, l_with_para->isChecked());
    }
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::createText - context menu "Create New Text" on a work: empty text (see createEmptyText())
 */
void M1MidPlane::TEIActions::createText(M1Store::Item_lv2* p_work, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_work = p_work;
    if(l_work == nullptr || !l_work->isFullVertex() || !l_work->isOfType(M1Env::WORKS_SIID)) return;

    QDialog l_dialog(p_tree);
    l_dialog.setWindowTitle("New Text");
    QFormLayout* l_form = new QFormLayout(&l_dialog);
    QLabel* l_work_label = new QLabel(&l_dialog);
    l_work_label->setTextFormat(Qt::PlainText);
    l_work_label->setText(QString(l_work->text()));
    l_form->addRow("Work:", l_work_label);
    QLineEdit* l_text_title = nullptr;
    QLineEdit* l_head_title = nullptr;
    QCheckBox* l_with_para = nullptr;
    addTextRows(&l_dialog, l_form, &l_text_title, &l_head_title, &l_with_para);
    QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
    QPushButton* l_create = l_buttons->addButton("Create", QDialogButtonBox::AcceptRole);
    l_create->setDefault(true);
    l_create->setEnabled(false);
    l_form->addRow(l_buttons);

    auto l_validate = [=](){
        l_create->setEnabled(!l_text_title->text().trimmed().isEmpty() && !l_head_title->text().trimmed().isEmpty());
    };
    QObject::connect(l_text_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    QObject::connect(l_head_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    QObject::connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    QObject::connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_text_title->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_text_title_text = l_text_title->text().trimmed();
    const QString l_head_title_text = l_head_title->text().trimmed();
    if(l_text_title_text.isEmpty() || l_head_title_text.isEmpty()) return;
    qCDebug(g_cat_tei_actions) << "New text" << l_text_title_text << "in" << l_work->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New text %1").arg(l_text_title_text));
        createEmptyText(l_work, l_text_title_text, l_head_title_text, l_with_para->isChecked());
    }
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::addWorkAuthor - context menu "Add Author" on a work: work --Written by--> Person
 *
 * The Person is picked in a list of all the Person nodes (PERSN instances) that are not yet authors of the work, filtered
 * by a search text: every word of it must appear (case-insensitive) in the search string of the Person (label + fields,
 * see Item_lv2::updateSearchStringFromFields()), or in its label if it has none. Sequential search (no index yet)
 */
void M1MidPlane::TEIActions::addWorkAuthor(M1Store::Item_lv2* p_work, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_work = p_work;
    if(l_work == nullptr || !l_work->isFullVertex() || !l_work->isOfType(M1Env::WORKS_SIID)) return;

    // current authors (excluded from the list)
    QSet<M1Env::ItemID> l_authors;
    for(M1Store::Item_lv2_iterator l_it = l_work->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::TEXT_WRITTEN_BY_SIID))
            l_authors.insert(l_it.at()->getTarget_lv2()->item_id());

    QDialog l_dialog(p_tree);
    l_dialog.setWindowTitle("Add Author");
    QFormLayout* l_form = new QFormLayout(&l_dialog);
    QLabel* l_work_label = new QLabel(&l_dialog);
    l_work_label->setTextFormat(Qt::PlainText);
    l_work_label->setText(QString(l_work->text()));
    l_form->addRow("Work:", l_work_label);
    QLineEdit* l_search = new QLineEdit(&l_dialog);
    l_search->setMinimumWidth(450);
    l_search->setClearButtonEnabled(true);
    l_search->setPlaceholderText("words of the names, dates, ...");
    l_form->addRow("Search:", l_search);
    QListWidget* l_list = new QListWidget(&l_dialog);
    l_list->setMinimumHeight(300);
    l_list->setSelectionMode(QAbstractItemView::SingleSelection);
    l_form->addRow("Persons:", l_list);

    // all the Person nodes (instances of PERSN), sorted by display text
    QList<std::pair<QString, M1Store::Item_lv2*>> l_persons;
    M1Store::Item_lv2* l_person_type = M1Store::Item_lv2::getExisting(M1Env::PERS_TYPE_SIID);
    for(M1Store::Item_lv2_iterator l_it = l_person_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            M1Store::Item_lv2* l_person = l_it.at()->getTarget_lv2();
            if(!l_person->isFullVertex() || l_authors.contains(l_person->item_id())) continue;
            QString l_names = PersonInterp::namesText(l_person);
            QString l_label = QString(l_person->text());
            QString l_display = l_names.isEmpty() ? l_label : (l_label.isEmpty() ? l_names : QString("%1 — %2").arg(l_names).arg(l_label));
            l_persons.append({l_display, l_person});
        }
    std::sort(l_persons.begin(), l_persons.end(),
              [](const auto& a, const auto& b){ return QString::localeAwareCompare(a.first, b.first) < 0; });
    for(const auto& l_p : l_persons){
        QListWidgetItem* l_item = new QListWidgetItem(l_p.first, l_list);
        l_item->setData(Qt::UserRole, QVariant::fromValue(l_p.second->item_id()));
        QString l_search_string = l_p.second->searchString();
        l_item->setData(Qt::UserRole + 1, l_search_string.isEmpty() ? QString(l_p.second->text()) : l_search_string);
    }

    QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
    QPushButton* l_ok = l_buttons->addButton("Add", QDialogButtonBox::AcceptRole);
    l_ok->setDefault(true);
    l_ok->setEnabled(false);
    l_form->addRow(l_buttons);

    auto l_update = [=](){
        QListWidgetItem* l_sel = l_list->currentItem();
        l_ok->setEnabled(l_sel != nullptr && l_sel->isSelected() && !l_sel->isHidden());
    };
    QObject::connect(l_search, &QLineEdit::textChanged, &l_dialog, [=](const QString& p_text){
        const QStringList l_words = p_text.split(QRegularExpression(R"(\s+)"), Qt::SkipEmptyParts);
        for(int i = 0; i < l_list->count(); i++){
            QListWidgetItem* l_item = l_list->item(i);
            const QString l_haystack = l_item->data(Qt::UserRole + 1).toString();
            bool l_match = true;
            for(const QString& l_word : l_words)
                if(!l_haystack.contains(l_word, Qt::CaseInsensitive)){ l_match = false; break; }
            l_item->setHidden(!l_match);
        }
        l_update();
    });
    QObject::connect(l_list, &QListWidget::itemSelectionChanged, &l_dialog, l_update);
    QObject::connect(l_list, &QListWidget::itemDoubleClicked, &l_dialog, [=, &l_dialog](){ if(l_ok->isEnabled()) l_dialog.accept(); });
    QObject::connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    QObject::connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_search->setFocus();
    if(l_dialog.exec() != QDialog::Accepted || !l_ok->isEnabled() || l_list->currentItem() == nullptr) return;

    M1Store::Item_lv2* l_person = M1Store::Item_lv2::getExisting(l_list->currentItem()->data(Qt::UserRole).value<M1Env::ItemID>());
    qCDebug(g_cat_tei_actions) << "Add author" << l_person->dbgShort() << "to" << l_work->dbgShort();
    {
        M1Store::Transaction l_archive_tx("Add author");
        // same placement as the TEI importer (TEIInterface::linkTextToWork()): authors in order, below the auto edges
        l_work->linkTo(l_person, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    }
    p_tree->mainWindow()->refresh();
}

/**
 * @brief M1MidPlane::TEIActions::importTeiText - context menu "Import TEI XML Text" on a folder: selection of one or more
 * TEI files, then import (see importTeiFiles())
 */
void M1MidPlane::TEIActions::importTeiText(M1Store::Item_lv2* p_folder, M1UI::TreeDisplay* p_tree){
    M1Store::Item_lv2* l_folder = p_folder;
    if(l_folder == nullptr || !l_folder->isFullVertex() || !l_folder->isOfType(M1Env::FOLDER_SIID)) return;

    // directory of the previous selection (this session)
    static QString ls_last_dir;
    const QStringList l_files = QFileDialog::getOpenFileNames(p_tree, "Import TEI XML Text", ls_last_dir,
                                                              "TEI XML files (*.xml);;All files (*)");
    if(l_files.isEmpty()) return;
    // import order = order of the texts under their work --> natural sort of the names (ch2 before ch10)
    QStringList l_sorted = l_files;
    QCollator l_collator;
    l_collator.setNumericMode(true);
    std::sort(l_sorted.begin(), l_sorted.end(), [&l_collator](const QString& a, const QString& b){
        return l_collator.compare(QFileInfo(a).fileName(), QFileInfo(b).fileName()) < 0;
    });
    ls_last_dir = QFileInfo(l_files.first()).absolutePath();
    importTeiFiles(l_folder, l_sorted, p_tree->mainWindow());
}

/**
 * @brief Asks whether the GUIDs missing in a TEI file must be supplied
 * @param p_name name of the file
 * @param p_parent parent of the dialog
 * @return true: "Yes - Proceed"; false: "No - Abort" (or dialog closed)
 */
static bool askSupplyGuids(const QString& p_name, QWidget* p_parent){
    QMessageBox l_box(QMessageBox::Question, "Import TEI XML Text",
                      "This XML TEI file does not have all the required GUID keys. Should I supply them?", QMessageBox::NoButton, p_parent);
    l_box.setInformativeText(QString("%1\n\nThe keys will be written into the file itself.").arg(p_name));
    l_box.setTextFormat(Qt::PlainText);
    QPushButton* l_yes = l_box.addButton("Yes - Proceed", QMessageBox::AcceptRole);
    QPushButton* l_no = l_box.addButton("No - Abort", QMessageBox::RejectRole);
    l_box.setDefaultButton(l_yes);
    l_box.setEscapeButton(l_no);
    l_box.exec();
    return l_box.clickedButton() == l_yes;
}

/**
 * @brief M1MidPlane::TEIActions::importTeiFiles - import of TEI XML files (as the -t option) from a folder's context menu,
 * with progress in the main window's footer
 *
 * One transaction per file (each import can be undone from the Rollback tab). The Work of each imported file is placed
 * under p_folder (folder --OWNS--> Work, if not there already). Warnings go to the "Import warnings" tab. On a blocking
 * error, the failed file's partial data is rolled back, the files already imported are kept, the remaining ones are not
 * imported, and the error is shown in a pop-up
 *
 * If a file does not have all its GUIDs, the user is asked whether to supply them (askSupplyGuids()): they are then added to
 * the file itself before its import (TEIInterface::supplyMissingGuids()). Otherwise the import stops there
 *
 * @param p_folder the folder whose context menu was used
 * @param p_files the TEI files, in import order
 * @param p_main_window the main window (progress, warnings, refresh)
 */
void M1MidPlane::TEIActions::importTeiFiles(M1Store::Item_lv2* p_folder, const QStringList& p_files, M1UI::MainWindow* p_main_window){
    if(p_folder == nullptr || p_files.isEmpty()) return;
    // the Edit tab may show items affected by the import (and would be released by the final refresh anyway)
    p_main_window->releaseEditWidget();

    const int l_n = p_files.size();
    QApplication::setOverrideCursor(Qt::WaitCursor);

    QStringList l_warnings;
    QString l_error;
    bool l_aborted = false;     // by the user
    int l_done = 0;
    for(int l_i = 0; l_i < l_n; l_i++){
        const QString l_path = p_files[l_i];
        const QString l_name = QFileInfo(l_path).fileName();
        const QString l_label = QString("Importing %1/%2: %3").arg(l_i + 1).arg(l_n).arg(l_name);
        p_main_window->showProgress(l_label, double(l_i) / l_n);
        TEIInterface::setProgressCallback([p_main_window, l_label, l_i, l_n](double p_fraction){
            p_main_window->showProgress(l_label, (l_i + std::clamp(p_fraction, 0.0, 1.0)) / l_n);
        });

        if(TEIInterface::countMissingGuids(l_path) > 0){
            QApplication::restoreOverrideCursor();
            const bool l_supply = askSupplyGuids(l_name, p_main_window);
            QApplication::setOverrideCursor(Qt::WaitCursor);
            if(!l_supply){
                l_aborted = true;
                break;
            }
            QString l_guid_error;
            if(!TEIInterface::supplyMissingGuids(l_path, l_guid_error)){
                l_error = QString("The GUID keys could not be added to %1:\n%2").arg(l_name, l_guid_error);
                if(l_done > 0) l_error += QString("\n\n%1 file(s) imported before it were kept.").arg(l_done);
                break;
            }
        }

        const int l_tx_before = M1Store::Archive::transactionCount();
        try{
            M1Store::Transaction l_archive_tx(QString("Import TEI %1").arg(l_name));
            TEIInterface::loadTeiGeneric(l_path);
            // the Work under the folder, once
            M1Store::Item_lv2* l_work = TEIInterface::lastWork();
            if(l_work != nullptr){
                bool l_already = false;
                for(M1Store::Item_lv2_iterator l_it = p_folder->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
                    if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
                       l_it.at()->target_item_id() == l_work->item_id()){
                        l_already = true;
                        break;
                    }
                if(!l_already)
                    p_folder->linkTo(l_work, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
            }
        }
        catch(const M1Env::M1Exception& e){
            l_error = QString("%1 (error %2)").arg(e.message()).arg(e.code());
        }
        catch(const std::exception& e){
            l_error = QString(e.what());
        }
        catch(...){
            l_error = "unknown error";
        }
        for(const QString& l_warning : TEIInterface::warnings())
            l_warnings.append(QString("%1: %2").arg(l_name, l_warning));

        if(!l_error.isEmpty()){
            // partial data of the failed file (its transaction was committed while the exception unwound)
            QString l_rollback_error;
            if(M1Store::Archive::transactionCount() > l_tx_before) l_rollback_error = M1Store::Archive::rollback(1);
            l_error = QString("Import of %1 failed:\n%2").arg(l_name, l_error);
            if(!l_rollback_error.isEmpty())
                l_error += QString("\n\nThe partial import of this file could not be undone: %1").arg(l_rollback_error);
            if(l_done > 0) l_error += QString("\n\n%1 file(s) imported before it were kept.").arg(l_done);
            if(l_i + 1 < l_n) l_error += QString("\n%1 remaining file(s) not imported.").arg(l_n - l_i - 1);
            break;
        }
        l_done++;
    }
    TEIInterface::setProgressCallback(nullptr);
    QApplication::restoreOverrideCursor();
    p_main_window->hideProgress();

    p_main_window->refresh();
    if(!l_warnings.isEmpty()) p_main_window->addWarnings("Import warnings", l_warnings);
    if(!l_error.isEmpty()) QMessageBox::critical(p_main_window, "Import TEI XML Text", l_error);
    else p_main_window->statusBar()->showMessage(QString(l_aborted ? "TEI import aborted, %1 file(s) imported" : "%1 TEI file(s) imported").arg(l_done), 10000);
}

/**
 * @brief A file name (without extension) made from a label: characters not allowed in file names replaced by '_'
 * @param p_label the label
 * @return the file name, "export" if nothing is left
 */
QString M1MidPlane::TEIActions::fileNameOf(const QString& p_label){
    static const QRegularExpression l_re_bad("[\\\\/:*?\"<>|\\x00-\\x1f]+");
    QString l_ret = p_label.simplified().replace(l_re_bad, "_").left(100).trimmed();
    return l_ret.isEmpty() ? QString("export") : l_ret;
}

/**
 * @brief Writes a file at once (QSaveFile: the file is only replaced if everything was written)
 * @param p_path the file
 * @param p_content its content (UTF-8)
 * @param p_error receives the reason of a failure
 * @return true on success
 */
static bool writeExportFile(const QString& p_path, const QString& p_content, QString& p_error){
    QSaveFile l_file(p_path);
    if(!l_file.open(QIODevice::WriteOnly)){
        p_error = QString("%1: %2").arg(p_path, l_file.errorString());
        return false;
    }
    l_file.write(p_content.toUtf8());
    if(!l_file.commit()){
        p_error = QString("%1: %2").arg(p_path, l_file.errorString());
        return false;
    }
    return true;
}

/// directory of the previous export (this session)
static QString g_last_export_dir;

/**
 * @brief M1MidPlane::TEIActions::exportText - context menu "Export TEI XML" on a text: the text as one TEI file
 * (header, header lists of its keys, body; see Interp::getTEIXML()). The senses of the lexicon are exported with the work
 */
void M1MidPlane::TEIActions::exportText(M1Store::Item_lv2* p_text, M1UI::TreeDisplay* p_tree){
    const QString l_path = QFileDialog::getSaveFileName(p_tree, "Export TEI XML",
                                                        QDir(g_last_export_dir).filePath(fileNameOf(p_text->text()) + ".xml"),
                                                        "TEI XML files (*.xml);;All files (*)");
    if(l_path.isEmpty()) return;
    g_last_export_dir = QFileInfo(l_path).absolutePath();
    QStringList l_warnings;
    QString l_error;
    if(!writeExportFile(l_path, Interp::getInterp(p_text)->getTEIXML(false, nullptr, &l_warnings), l_error)){
        QMessageBox::warning(p_tree, "Export TEI XML", QString("The file could not be written:\n%1").arg(l_error));
        return;
    }
    QMessageBox::information(p_tree, "Export TEI XML",
                             QString("\"%1\" exported to\n%2\n\nThe definitions (senses) of its lexicon entries are exported with its work (\"Export TEI XML with Lexicon\").%3")
                                 .arg(p_text->text(), l_path, l_warnings.isEmpty() ? QString() : "\n\nWarnings:\n- " + l_warnings.join("\n- ")));
}

/**
 * @brief M1MidPlane::TEIActions::exportWork - context menu "Export TEI XML" / "Export TEI XML with Lexicon" on a work:
 * into a directory, one file per text ("NN title.xml", in the order of the texts) then, with the lexicon, the lexicon files ("NN lexicon - source.xml"), so that importing
 * all of them in name order (as "Import TEI XML Text" does) rebuilds the work. Existing files are replaced
 * @param p_with_lexicon true to write the lexicon files as well
 */
void M1MidPlane::TEIActions::exportWork(M1Store::Item_lv2* p_work, const bool p_with_lexicon, M1UI::TreeDisplay* p_tree){
    const auto l_work = std::dynamic_pointer_cast<WorkInterp>(Interp::getInterp(p_work));
    if(l_work == nullptr) return;
    const auto l_texts = l_work->texts();
    if(l_texts.isEmpty()){
        QMessageBox::information(p_tree, "Export TEI XML", QString("\"%1\" has no text to export.").arg(p_work->text()));
        return;
    }
    const QString l_dir = QFileDialog::getExistingDirectory(p_tree, QString("Export \"%1\" into the directory").arg(p_work->text()),
                                                            g_last_export_dir);
    if(l_dir.isEmpty()) return;
    g_last_export_dir = l_dir;

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QStringList l_warnings;
    QStringList l_errors;
    int l_n = 0;
    const int l_width = QString::number(l_texts.size() + 9).length() < 2 ? 2 : QString::number(l_texts.size() + 9).length();
    auto l_name = [&l_n, l_width](const QString& p_label){return QString("%1 %2.xml").arg(++l_n, l_width, 10, QChar('0')).arg(fileNameOf(p_label));};
    for(const auto& l_text : l_texts){
        QString l_error;
        if(!writeExportFile(QDir(l_dir).filePath(l_name(l_text->myself()->text())), l_text->getTEIXML(false, nullptr, &l_warnings), l_error))
            l_errors.append(l_error);
    }
    Interp::TEIFileList l_lexicons;
    if(p_with_lexicon) l_work->getTEIXML(true, &l_lexicons);
    for(const auto& l_lexicon : l_lexicons){
        QString l_error;
        if(!writeExportFile(QDir(l_dir).filePath(l_name("lexicon - " + l_lexicon.first)), l_lexicon.second, l_error))
            l_errors.append(l_error);
    }
    QApplication::restoreOverrideCursor();

    QString l_message = QString("\"%1\": %2 text file(s)%3 written to\n%4")
                            .arg(p_work->text()).arg(l_texts.size())
                            .arg(p_with_lexicon ? QString(" and %1 lexicon file(s)").arg(l_lexicons.size()) : QString()).arg(l_dir);
    if(!l_errors.isEmpty()) l_message += "\n\nErrors:\n- " + l_errors.join("\n- ");
    if(!l_warnings.isEmpty()) l_message += "\n\nWarnings:\n- " + l_warnings.join("\n- ");
    if(l_errors.isEmpty()) QMessageBox::information(p_tree, "Export TEI XML", l_message);
    else QMessageBox::warning(p_tree, "Export TEI XML", l_message);
}
