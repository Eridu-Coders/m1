#include <QMouseEvent>
#include <QPainter>
#include <QBoxLayout>

#include "m1D_tree_display.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1B_archive.h"

#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QPushButton>

Q_LOGGING_CATEGORY(g_cat_tree_display, "tree_display")

M1UI::TreeDisplay::TreeDisplay(QWidget *p_parent, MainWindow *p_main_window) : QScrollArea{p_parent}{
    M1_FUNC_ENTRY(g_cat_tree_display, QString("TreeDisplay started yay"));

    m_main_window = p_main_window;
    // setMouseTracking(true);
    // addTestWidgets();
    QFont f("Noto Mono", 12);
    this->setFont(f);
    this->setMinimumWidth(450);

    QPalette p = this->palette();
    p.setColor(QPalette::Window, QColor(QColor(30, 30, 30)));
    this->setPalette(p);
    this->setBackgroundRole(QPalette::Window);
    this->setAutoFillBackground(true);

    this->createScrollWidget();
    addRow(M1Store::Item_lv2::getExisting(M1Env::HOME_SIID));

    m_new_edge_type = M1Store::StorageStatic::getSelectableEdgeTypes()[0];
    m_new_vertex_type = M1Store::StorageStatic::getSelectableVertexTypes()[0];
    qCDebug(g_cat_tree_display) << "Default Edge type : " << m_new_edge_type->mnemonic();

    // this->setAcceptDrops(true);
    // this->setMouseTracking(true);

    M1_FUNC_EXIT
}

void M1UI::TreeDisplay::purge(){
    qCDebug(g_cat_tmp_spotlight) << "PURGE";
    for(auto l_tree_row : m_tree_row_list) {
        qCDebug(g_cat_tmp_spotlight) << l_tree_row->dbgOneLiner();
        l_tree_row->freezeDebug();
    }
}

void M1UI::TreeDisplay::createScrollWidget(){
    m_scroll_area_widget = new QWidget(this);
    m_vb_layout = new QVBoxLayout(m_scroll_area_widget);
    m_scroll_area_widget->setLayout(m_vb_layout);
    this->setWidget(m_scroll_area_widget);
    m_vb_layout->setSpacing(0);
    m_vb_layout->setContentsMargins(0, 0, 0, 0);
}

/*
void M1UI::TreeDisplay::mouseMoveEvent(QMouseEvent *p_event){
    qCDebug(g_cat_tree_display) << QString("TD mouse move event") << p_event->position();
}*/

void M1UI::TreeDisplay::htmlReceive(const QString& p_html){
    M1_FUNC_ENTRY(g_cat_tmp_spotlight, QString("html received - len: %1").arg(p_html.length()))
    emit emitHtml(p_html);
    M1_FUNC_EXIT
}

void M1UI::TreeDisplay::paintEvent(QPaintEvent* p_event){
    M1_FUNC_ENTRY(g_cat_tree_display, QString("paintEvent (%1, %2 --> %3, %4)")
                                      .arg(p_event->rect().topLeft().x())
                                      .arg(p_event->rect().topLeft().y())
                                      .arg(p_event->rect().bottomRight().x())
                                      .arg(p_event->rect().bottomRight().y()))

    /*
    QPainter p(this);
    p.drawLine(
        p_event->rect().topLeft().x(),
        p_event->rect().topLeft().y(),
        p_event->rect().bottomRight().x(),
        p_event->rect().bottomRight().y());
    */

    //variousTests();
    M1_FUNC_EXIT
}

/**
 * @brief M1UI::TreeDisplay::addRow
 * @param p_root
 */
void M1UI::TreeDisplay::addRow(M1Store::Item_lv2* p_root){
    M1_FUNC_ENTRY(g_cat_tree_display, QString("p_root: %1").arg(p_root->dbgShort()));
    m_root = p_root;

    QVector<M1Store::ItemID> l_alrady_traversed;
    qCDebug(g_cat_tmp_spotlight) << "before recur" << m_vb_layout->count() << this->widget()->children().count() << m_tree_row_list.count();
    M1UI::TreeRow* l_auto_edge_row = addRowRecur(p_root, 0, l_alrady_traversed);
    qCDebug(g_cat_tmp_spotlight) << "after recur" << m_vb_layout->count() << this->widget()->children().count() << m_tree_row_list.count();

    m_vb_layout->addStretch();
    qCDebug(g_cat_tree_display) << "after stretch" << m_vb_layout->count() << this->widget()->children().count() << m_tree_row_list.count();
    // std::cout << "Class name: " << typeid(m_vb_layout->).name() << std::endl;
    // l_vb->addStretch();

    this->setWidgetResizable(true);
    this->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    // not when explicitly hidden: the right tree is a QTabWidget page, hidden while another tab is current --
    // showing it would make it appear through the current tab
    if(!this->testAttribute(Qt::WA_WState_ExplicitShowHide) || !this->isHidden()) this->show();

    if(l_auto_edge_row != nullptr) l_auto_edge_row->setFocus(Qt::OtherFocusReason);

    qCDebug(g_cat_tree_display) << "Font family : " << this->fontInfo().family();
    qCDebug(g_cat_tree_display) << "Font style  : " << this->fontInfo().style();
    qCDebug(g_cat_tree_display) << "Font height : " << this->fontMetrics().height();
    M1_FUNC_EXIT
}

/**
 * @brief M1UI::TreeDisplay::addRowRecur
 *
 * \todo generalize special case of edges to edges (occurrence edges and TW_SECTION_2_OCC_BEGIN_SIID / TW_SECTION_2_OCC_END_SIID below)
 *
 * @param p_root
 * @param p_depth
 * @param p_edges_alrady_traversed
 * @return
 */
M1UI::TreeRow* M1UI::TreeDisplay::addRowRecur(
    M1Store::Item_lv2* p_root,
    int p_depth,
    QVector<M1Store::ItemID>& p_edges_alrady_traversed)
{
    M1_FUNC_ENTRY(g_cat_tree_display, QString("current p_root: %1").arg(p_root->dbgShort()));

    // the row that materializes the AUTO edge and will be returned to addRow()
    M1UI::TreeRow* l_auto_edge_row = nullptr;

    for(M1Store::Item_lv2_iterator it = p_root->getIteratorTop(); !it.beyondEnd(); it.next()){
        M1UI::TreeRow* l_tr = nullptr;
        // deleted edges are not displayed
        if(it.at()->isDead()) continue;
        // "fields" unticked --> only full edges leading to full vertices
        if(!m_show_fields && !(it.at()->isFullEdge() && it.at()->getTarget_lv2()->isFullVertex())) continue;
        // instantiate the line for this edge
        if(it.at()->isOfType(M1Env::AUTO_SIID)){
            qCDebug(g_cat_tree_display) << "current edge (auto) : " << it.at()->dbgShort() << " Auto? " << it.at()->isOfType(M1Env::AUTO_SIID);
            if(p_depth == 0){
                l_tr = new M1UI::TreeRow(it.at(), this, p_depth);
                l_auto_edge_row = l_tr;
            }
            // AUTO edges are ignored if encountered at depths > 0
            else continue;
        }
        else if(p_edges_alrady_traversed.contains(it.at()->item_id()))
            continue;
        else {
            // any other edge, i.e. not AUTO or already traversed
            qCDebug(g_cat_tree_display) << "current edge (regular) : " << it.at()->dbgShort();
            l_tr = new M1UI::TreeRow(it.at(), this, p_depth);
        }
        // because of the else clause above, l_ti is always non-null at this point
        m_tree_row_list.append(l_tr);

        QObject::connect(l_tr, &M1UI::TreeRow::gotoVertex,
                         this, &M1UI::TreeDisplay::gotoVertex);
        QObject::connect(l_tr, &M1UI::TreeRow::emitHtml,
                         this, &M1UI::TreeDisplay::htmlReceive);
        QObject::connect(l_tr, &M1UI::TreeRow::emitEdit,
                         m_main_window, &M1UI::MainWindow::editReceive);
        QObject::connect(l_tr, &M1UI::TreeRow::emitFocusedVertex,
                         this, &M1UI::TreeDisplay::focusedVertexReceive);

        // recur if this edge is open and not already traversed
        if(it.at()->flags() & M1Env::EDGE_IS_OPEN && !p_edges_alrady_traversed.contains(it.at()->item_id())){
            qCDebug(g_cat_tree_display) << "current edge (open) : " << it.at()->dbgShort();
            p_edges_alrady_traversed.append(it.at()->item_id());

            if(it.at()->hasReciprocal())
                p_edges_alrady_traversed.append(it.at()->getReciprocalEdge_lv2()->item_id());
            addRowRecur(l_tr->where_to_go(), p_depth+1, p_edges_alrady_traversed);

            // special case of edges to edges (occurrence endges) --> to be generalized (see todo item in doc header)
            /*
            if(it.at()->isOfType(M1Env::TW_SECTION_2_OCC_BEGIN_SIID) || it.at()->isOfType(M1Env::TW_SECTION_2_OCC_END_SIID))
                addRowRecur(it.at()->getTarget_lv2()->getTarget_lv2(), p_depth+1, p_edges_alrady_traversed);
            else{
                p_edges_alrady_traversed.append(it.at()->getReciprocalEdge_lv2()->item_id());
                addRowRecur(it.at()->getTarget_lv2(), p_depth+1, p_edges_alrady_traversed);
            }
            */
        }
    }
    M1_FUNC_EXIT
    return l_auto_edge_row;
}

/**
 * @brief M1UI::TreeDisplay::goHome
 */
void M1UI::TreeDisplay::goHome(){
    M1_FUNC_ENTRY(g_cat_tree_display, QString("go Home"))
    gotoVertex(M1Store::Item_lv2::getExisting(M1Env::HOME_SIID));
    M1_FUNC_EXIT
}

/**
 * @brief M1UI::TreeDisplay::gotoVertex
 * @param p_new_vertex
 * @param p_sender
 */
void M1UI::TreeDisplay::gotoVertex(M1Store::Item_lv2* p_new_vertex){
    M1_FUNC_ENTRY(g_cat_tree_display, QString("gotoVertex %1").arg(p_new_vertex == nullptr ? m_root->dbgShort() : p_new_vertex->dbgShort()))

    m_being_dragged = nullptr;

    // blocks focus events
    FocusEventsBlocker *l_filter = new FocusEventsBlocker(this);
    this->installEventFilter(l_filter);
    // blocks update / repaint events
    this->setUpdatesEnabled(false);
    qCDebug(g_cat_tmp_spotlight) << QString("before m_scroll_area_widget delete: L: %1 W: %2 M: %3")
                                       .arg(m_vb_layout->count())
                                       .arg(m_scroll_area_widget->children().count())
                                       .arg(m_tree_row_list.count());

    QWidget *l_widget_to_delete = this->takeWidget();
    // Or for a specific type:
    for(M1UI::TreeRow* l_row: m_tree_row_list){
        qCDebug(g_cat_tmp_spotlight) << "Child Deparenting:" << l_row->dbgOneLiner();
        l_row->deParentTarget();
    }
    if (l_widget_to_delete) delete l_widget_to_delete;

    // both have been deleted by the operation above so are set to nullptr for safety's sake
    m_scroll_area_widget = nullptr;
    m_vb_layout = nullptr;

    // erase TreeRow list
    M1UI::TreeRow::clear_row_list();

    // re-create the scroll area widget and its layout
    this->createScrollWidget();

    qCDebug(g_cat_tree_display) << QString("before m_tree_row_list clear: L: %1 W: %2 M: %3")
                                       .arg(m_vb_layout->count())
                                       .arg(m_scroll_area_widget->children().count())
                                       .arg(m_tree_row_list.count());
    m_tree_row_list.clear();
    // remove stretch item at end
    qCDebug(g_cat_tree_display) << QString("after m_tree_row_list clear: L: %1 W: %2 M: %3")
                                       .arg(m_vb_layout->count())
                                       .arg(m_scroll_area_widget->children().count())
                                       .arg(m_tree_row_list.count());

    /*
    if(m_old_tree_row != nullptr){
        qCDebug(g_cat_tree_display) << "delete m_old_interp" << m_old_tree_row->dbgOneLiner();
        delete m_old_tree_row;
        m_old_tree_row = nullptr;
    }
    for(M1UI::TreeRow *l_tree_row : std::as_const(m_tree_row_list)) l_tree_row->blockFocusEvents();
    for(M1UI::TreeRow *l_tree_row : std::as_const(m_tree_row_list)){
        // l_interp->deleteProxy();
        if(l_tree_row == p_sender){
            qCDebug(g_cat_tree_display) << "skipping seletion of sender: " << p_sender->dbgOneLiner();
            m_old_tree_row = l_tree_row;
        }
        else
            delete l_tree_row;
    m_vb_layout->removeItem(m_vb_layout->itemAt(0));

    for(int i=0; i<m_vb_layout->count(); i++)
        qCDebug(g_cat_tree_display) << "Layout" << i << m_vb_layout->itemAt(i)->spacerItem() << m_vb_layout->itemAt(i)->widget();
    for(int i=0; i<this->widget()->children().count(); i++)
        qCDebug(g_cat_tree_display) << "m_scroll_area_widget" << i << m_scroll_area_widget->children().at(i);
    }*/

    // re-create list of rows ...
    if(p_new_vertex == nullptr)
        // ... from the same root (if only for update purposes)
        addRow(m_root);
    else
        // ... or from the new root given in parameter if not null
        addRow(p_new_vertex);

    // restore normal operations
    this->setUpdatesEnabled(true);
    this->removeEventFilter(l_filter);
    delete l_filter;

    qCDebug(g_cat_tree_display) << QString("at end: L: %1 W: %2 M: %3")
                                       .arg(m_vb_layout->count())
                                       .arg(m_scroll_area_widget->children().count())
                                       .arg(m_tree_row_list.count());
    M1_FUNC_EXIT
}

/**
 * @brief M1UI::TreeDisplay::edgeTypeSelected
 * @param p_index
 */
void M1UI::TreeDisplay::edgeTypeSelected(int p_index){
    qCDebug(g_cat_tree_display) << "Edge type : " << M1Store::StorageStatic::getSelectableEdgeTypes()[p_index]->mnemonic();
    m_new_edge_type = M1Store::StorageStatic::getSelectableEdgeTypes()[p_index];
}

/**
 * @brief M1UI::TreeDisplay::vertexTypeSelected
 * @param p_index
 */
void M1UI::TreeDisplay::vertexTypeSelected(int p_index){
    qCDebug(g_cat_tree_display) << "Vertex type : " << M1Store::StorageStatic::getSelectableVertexTypes()[p_index]->mnemonic();
    m_new_vertex_type = M1Store::StorageStatic::getSelectableVertexTypes()[p_index];
}

/**
 * @brief M1UI::TreeDisplay::newEdgeType
 * @return
 */
M1Store::SpecialItem* M1UI::TreeDisplay::newEdgeType(){
    qCDebug(g_cat_tree_display) << "Current Edge type : " << m_new_edge_type->mnemonic();
    return m_new_edge_type;
}

/**
 * @brief M1UI::TreeDisplay::newVertexType
 * @return
 */
M1Store::SpecialItem* M1UI::TreeDisplay::newVertexType(){
    qCDebug(g_cat_tree_display) << "Current Vertex type : " << m_new_vertex_type->mnemonic();
    return m_new_vertex_type;
}

void M1UI::TreeDisplay::create_descendant_auto(){create_descendant(M1Store::InsertionPoint::below_auto);}
void M1UI::TreeDisplay::create_descendant_bottom(){create_descendant(M1Store::InsertionPoint::at_bottom);}
/**
 * @brief M1UI::TreeRow::create_descendant
 */
void M1UI::TreeDisplay::create_descendant(M1Store::InsertionPoint p_where){
    M1Store::SpecialItem* l_new_edge_type = newEdgeType();
    M1Store::SpecialItem* l_new_vertex_type = newVertexType();
    qCDebug(g_cat_tree_row) << QString("Create New Descendant") <<
        "Edge Type:" << l_new_edge_type->mnemonic() <<
        "Vertex Type:" << l_new_vertex_type->mnemonic() <<
        m_target_for_menu_actions->dbgOneLiner();

    m_target_for_menu_actions->createDescendant(l_new_edge_type, l_new_vertex_type, p_where);
    gotoVertex(nullptr);
}
/**
 * @brief after a rollback: if the root vertex no longer exists (created by a rolled-back transaction), go back to Home
 * (the tree is not rebuilt here)
 */
void M1UI::TreeDisplay::ensureValidRoot(){
    if(!M1Store::Archive::vertexAlive(m_root)) m_root = M1Store::Item_lv2::getExisting(M1Env::HOME_SIID);
}

/**
 * @brief M1UI::TreeDisplay::delete_edge - context menu "Delete Edge": marks the edge of the clicked row (and its reciprocal) as EDGE_DEAD
 */
void M1UI::TreeDisplay::delete_edge(){
    M1Store::Item_lv2* l_edge = m_edge_for_menu_actions;
    if(l_edge == nullptr || l_edge->isDead() || l_edge->isOfType(M1Env::AUTO_SIID)) return;

    const QString l_target_text = l_edge->isFullEdge() ? QString(l_edge->getTarget_lv2()->text()) : QString(l_edge->text());
    if(QMessageBox::question(this, "Delete Edge",
                             QString("Delete the edge leading to \"%1\"?").arg(l_target_text)) != QMessageBox::Yes)
        return;

    qCDebug(g_cat_tree_display) << "Delete edge" << l_edge->dbgShort();
    {
        M1Store::Transaction l_archive_tx("Delete edge");
        l_edge->deleteEdge();
    }
    m_edge_for_menu_actions = nullptr;
    // full refresh: Interps already initialized (child lists, headings) may still reference the deleted edge's target
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::create_tei_div - context menu "Add New <div>" on a text or a <div>
 *
 * The new <div> is added at the bottom of its parent, with the same structure as the TEI importer produces
 * (TEIInterface::create_div() / create_chunk()): <div> vertex (@type, @n fields) owning a <head> chunk which
 * owns a Characters chunk holding the heading text. @type: "chapter" under a text, "section" under a chapter,
 * "subsection" further down
 */
void M1UI::TreeDisplay::create_tei_div(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_parent = m_target_for_menu_actions->myself();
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
    QDialog l_dialog(this);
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
    QDialogButtonBox* l_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &l_dialog);
    QPushButton* l_create = l_buttons->addButton("Create", QDialogButtonBox::AcceptRole);
    l_create->setDefault(true);
    l_create->setEnabled(false);
    l_form->addRow(l_buttons);
    connect(l_heading, &QLineEdit::textChanged, l_create, [l_create](const QString& p_text){ l_create->setEnabled(!p_text.trimmed().isEmpty()); });
    connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_heading->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_div_n = QString::number(l_n->value());
    const QString l_heading_text = l_heading->text().trimmed();
    if(l_heading_text.isEmpty()) return;
    qCDebug(g_cat_tree_display) << "New <div>" << l_type << l_div_n << l_heading_text << "under" << l_parent->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New <div> %1 %2").arg(l_type).arg(l_div_n));

        // <div>
        M1Store::Item_lv2* l_div = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, QString("type=[%1] n=%2").arg(l_type).arg(l_div_n));
        l_div->setType(M1Env::TEXT_DIV_SIID);
        l_parent->linkTo(l_div, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        l_div->setFieldEdge(l_type, M1Env::TEI_TYPE_ATTR_SIID);
        l_div->setFieldEdge(l_div_n, M1Env::TEI_N_ATTR_SIID);

        // <head>
        M1Store::Item_lv2* l_head = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Heading");
        l_head->setType(M1Env::TEXT_CHUNK_SIID);
        l_head->setFieldEdge("head", M1Env::TEI_TAG_NAME_SIID);
        l_div->linkTo(l_head, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

        // heading text
        M1Store::Item_lv2* l_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_heading_text);
        l_chars->setType(M1Env::TEXT_CHUNK_SIID);
        l_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
        l_head->linkTo(l_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    }
    // full refresh: the parent's Interp (child list) is cached
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::create_tei_paragraph - context menu "Create <p>" on a <div>
 *
 * The new <p> is added at the bottom of the <div>, with the same structure as the TEI importer produces
 * (TEIInterface::create_paragraph_quote() / create_chunk()): <p> vertex owning a single Characters chunk
 * reading "[New Paragraph]"
 */
void M1UI::TreeDisplay::create_tei_paragraph(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_div = m_target_for_menu_actions->myself();
    if(l_div == nullptr || !l_div->isOfType(M1Env::TEXT_DIV_SIID)) return;

    // label "Paragraph <k>": k = number of the existing (live) <p> children + 1
    int l_p_count = 0;
    for(M1Store::Item_lv2_iterator l_it = l_div->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_PARA_SIID))
            l_p_count++;

    qCDebug(g_cat_tree_display) << "New <p> under" << l_div->dbgShort();
    {
        M1Store::Transaction l_archive_tx("New <p>");

        M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, QString("Paragraph %1").arg(l_p_count + 1));
        l_para->setType(M1Env::TEXT_PARA_SIID);
        l_div->linkTo(l_para, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

        M1Store::Item_lv2* l_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "[New Paragraph]");
        l_chars->setType(M1Env::TEXT_CHUNK_SIID);
        l_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
        l_para->linkTo(l_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
    }
    // full refresh: the <div>'s Interp (child list) is cached
    m_main_window->refresh();
}

void M1UI::TreeDisplay::dbg_interp_cache(){
    qCDebug(g_cat_tmp_spotlight()) << "dbg_interp_cache";
    emit emitHtml(M1MidPlane::Interp::dbgMapContents(true));
}

void M1UI::TreeDisplay::garbageCollect(){
    qCDebug(g_cat_tmp_spotlight()) << "Garbage Collection";
    M1MidPlane::Interp::garbageCollect();
    emit emitHtml(M1MidPlane::Interp::dbgMapContents(true));
}
// ------------------------------------------ Tests --------------------------------------------------------------
/*
void M1UI::TreeDisplay::variousTests(){
    M1_FUNC_ENTRY(g_cat_tree_display, "Various Tests")

    QFontMetrics l_fm(this->font());
    qDebug() << (
                    QString("Family        : %1\n").arg(this->font().family()) +
                    QString("pixelSize()   : %1\n").arg(this->font().pixelSize()) +
                    QString("pointSize()   : %1\n").arg(this->font().pointSize()) +
                    QString("pointSizeF()  : %1\n").arg(this->font().pointSizeF()) +
                    QString("size of 'a'   : %1 %2\n").arg(l_fm.boundingRect('a').width()).arg(l_fm.boundingRect('a').height()) +
                    QString("size of 'A'   : %1 %2\n").arg(l_fm.boundingRect('A').width()).arg(l_fm.boundingRect('A').height()) +
                    QString("size of 'W'   : %1 %2\n").arg(l_fm.boundingRect('W').width()).arg(l_fm.boundingRect('W').height()) +
                    QString("size of 'What the fuck is this pixel' : %1 %2\n").arg(l_fm.boundingRect("What the fuck is this pixel").width()).arg(l_fm.boundingRect("What the fuck is this pixel").height()) +
                    QString("Default Family: %1\n").arg(this->font().defaultFamily())
                    ).toUtf8().constData();

    M1Env::M1EnvStatic::setSilentMode(true);
    // QLoggingCategory::setFilterRules("*.debug=false\n"
    //                                  "dump.debug=true");

    QList<M1Store::Item_lv2*> l_the_list;
    M1Store::Item_lv2* l_item_1 = M1Store::Item_lv2::getExisting("HOME_");
    M1Store::Item_lv2* l_item_2 = M1Store::Item_lv2::getExisting("TWORD");
    M1Store::Item_lv2* l_item_3 = M1Store::Item_lv2::getExisting("ME___");
    l_the_list.append(l_item_1);
    l_the_list.append(l_item_2);
    l_the_list.append(l_item_3);
    qCDebug(g_cat_silence) << "l_item_1 :" << l_item_1;
    qCDebug(g_cat_silence) << "l_item_2 :" << l_item_2;
    qCDebug(g_cat_silence) << "l_item_3 :" << l_item_3;
    qCDebug(g_cat_silence) << "List to string: ";
    // qCDebug(g_cat_silence) << M1Env::vectorToString(l_the_list);
    qCDebug(g_cat_silence) << l_the_list;

    QList<M1Store::ItemID> l_list_2;
    l_list_2.append(45);
    l_list_2.append(38);
    l_list_2.append(6);
    qCDebug(g_cat_silence) << "List to string (l_list_2) : ";
    qCDebug(g_cat_silence) << l_list_2;

    qCDebug(g_cat_silence) << "lv0 l_item_1 :" << static_cast<M1Store::Item_lv0*>(l_item_1);

    // QLoggingCategory::setFilterRules("*.debug=true");
    // QLoggingCategory::setFilterRules("qt.*.debug=false");
    M1Env::M1EnvStatic::setSilentMode(true);

    M1_FUNC_EXIT
}

class TestWidget : public QWidget{
private:
    QColor m_color;
    QString m_name;
public:
    TestWidget(QColor p_color, const QString& p_name) : QWidget(){
        M1_FUNC_ENTRY(g_cat_tree_display, QString("Test Widget Constructor: ") + p_name);
        qCDebug(g_cat_tree_display) << "baseSize()" << this->baseSize();
        qCDebug(g_cat_tree_display) << "rect()" << this->rect();
        m_color = p_color;
        m_name = p_name;
        setMinimumHeight(25);
        setMaximumHeight(25);
        M1_FUNC_EXIT
    }
    void paintEvent(QPaintEvent* p_event){
        QPainter p(this);
        p.setPen(Qt::white);
        p.drawText(QPoint(5, 15), m_name);
        p.setPen(m_color);
        p.drawRect(this->rect().topLeft().x(),
                   this->rect().topLeft().y(),
                   this->rect().width()-1,
                   this->rect().height()-1);
        qCDebug(g_cat_tree_display) << m_name << " height: " << this->rect().height();
    }
    void resizeEvent(QResizeEvent *p_event){
        qCDebug(g_cat_tree_display) << m_name << " resized: " << p_event->size();
    }
};

void M1UI::TreeDisplay::addTestWidgets(){
    QVBoxLayout* l_vb = new QVBoxLayout();
    l_vb->setSpacing(0);
    l_vb->setContentsMargins(0, 0, 0, 0);
    int l_count = 30;
    for(int i=0; i<l_count; i++){
        auto l_col = Qt::white;
        switch (i%4) {
        case 0:
            l_col = Qt::red;
            break;
        case 1:
            l_col = Qt::blue;
            break;
        case 2:
            l_col = Qt::yellow;
            break;
        case 3:
            l_col = Qt::green;
            break;
        default:
            break;
        }
        // TestWidget* l_tw = new TestWidget(w, l_col, QString("TW%1").arg(i));
        TestWidget* l_tw = new TestWidget(l_col, QString("TW%1").arg(i));
        l_vb->addWidget(l_tw);
    }
    l_vb->addStretch();

    QWidget* l_scroll_area_widget = new QWidget();
    l_scroll_area_widget->setLayout(l_vb);

    this->setWidget(l_scroll_area_widget);
    this->setWidgetResizable(true);
    this->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    this->show();
}


*/
