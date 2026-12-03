#include <QMouseEvent>
#include <QPainter>
#include <QBoxLayout>

#include "m1D_tree_display.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1B_archive.h"
#include "m1B_tei_interface.h"
#include "m1B_aichat.h"
#include <QInputDialog>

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
    m_auto_edge_row = l_auto_edge_row;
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
 * @brief push p_vertex at the end of a history list, dropping the oldest entries beyond HISTORY_DEPTH
 */
void M1UI::TreeDisplay::pushHistory(QList<M1Store::Item_lv2*>& p_history, M1Store::Item_lv2* p_vertex){
    if(p_vertex == nullptr) return;
    p_history.append(p_vertex);
    while(p_history.size() > HISTORY_DEPTH) p_history.removeFirst();
}

/**
 * @brief pop the most recent entry of a history list, skipping vertices that no longer exist (rollback)
 * or that are the current root
 * @return the vertex, or nullptr if the list is exhausted
 */
M1Store::Item_lv2* M1UI::TreeDisplay::popHistory(QList<M1Store::Item_lv2*>& p_history){
    while(!p_history.isEmpty()){
        M1Store::Item_lv2* l_vertex = p_history.takeLast();
        if(l_vertex != m_root && M1Store::Archive::vertexAlive(l_vertex)) return l_vertex;
    }
    return nullptr;
}

void M1UI::TreeDisplay::emitHistoryState(){
    emit historyChanged(!m_back_history.isEmpty(), !m_forward_history.isEmpty());
}

/**
 * @brief Back button: return to the previous root; the current one goes to the Forward list
 */
void M1UI::TreeDisplay::goBack(){
    M1Store::Item_lv2* l_target = popHistory(m_back_history);
    if(l_target != nullptr){
        pushHistory(m_forward_history, m_root);
        rebuildTree(l_target);
    }
    emitHistoryState();
}

/**
 * @brief Forward button: redo a move undone by Back; the current root goes back to the Back list
 */
void M1UI::TreeDisplay::goForward(){
    M1Store::Item_lv2* l_target = popHistory(m_forward_history);
    if(l_target != nullptr){
        pushHistory(m_back_history, m_root);
        rebuildTree(l_target);
    }
    emitHistoryState();
}

/**
 * @brief M1UI::TreeDisplay::gotoVertex - a move to a new root (recorded in the Back history) or, if p_new_vertex is null
 * or the current root, a plain refresh (not recorded)
 * @param p_new_vertex
 */
void M1UI::TreeDisplay::gotoVertex(M1Store::Item_lv2* p_new_vertex){
    if(p_new_vertex != nullptr && p_new_vertex != m_root){
        pushHistory(m_back_history, m_root);
        m_forward_history.clear();
        emitHistoryState();
    }
    rebuildTree(p_new_vertex);
}

/**
 * @brief move to p_new_vertex (recorded in the history) and show it in the right-hand panels, as if its row had been clicked
 * (used by the internal m1: links of the HTML view)
 */
void M1UI::TreeDisplay::gotoVertexAndShow(M1Store::Item_lv2* p_new_vertex){
    gotoVertex(p_new_vertex);
    if(m_auto_edge_row != nullptr) m_auto_edge_row->emitSignals();
}

/**
 * @brief M1UI::TreeDisplay::rebuildTree - rebuilds all rows from p_new_vertex (or from the current root if null)
 * @param p_new_vertex
 */
void M1UI::TreeDisplay::rebuildTree(M1Store::Item_lv2* p_new_vertex){
    M1_FUNC_ENTRY(g_cat_tree_display, QString("rebuildTree %1").arg(p_new_vertex == nullptr ? m_root->dbgShort() : p_new_vertex->dbgShort()))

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
    m_auto_edge_row = nullptr;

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
    // history entries may also designate rolled-back vertices
    m_back_history.removeIf([](M1Store::Item_lv2* v){return !M1Store::Archive::vertexAlive(v);});
    m_forward_history.removeIf([](M1Store::Item_lv2* v){return !M1Store::Archive::vertexAlive(v);});
    emitHistoryState();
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
 * owns a Characters chunk holding the heading text, optionally ("Create First Paragraph" box) followed by a <p>
 * owning a "New Chunk" Characters chunk.
 * @type: "chapter" under a text, "section" under a chapter,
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
    QCheckBox* l_with_para = new QCheckBox("Create First Paragraph", &l_dialog);
    l_with_para->setChecked(true);
    l_form->addRow(l_with_para);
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
    const bool l_create_para = l_with_para->isChecked();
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

        // optional first <p>, holding a "New Chunk" Characters chunk
        if(l_create_para){
            M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Paragraph 1");
            l_para->setType(M1Env::TEXT_PARA_SIID);
            l_div->linkTo(l_para, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);

            M1Store::Item_lv2* l_para_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "New Chunk");
            l_para_chars->setType(M1Env::TEXT_CHUNK_SIID);
            l_para_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
            l_para->linkTo(l_para_chars, M1Env::OWNS_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_top);
        }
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

/**
 * @brief true if the vertex is part of a TEI work (work, subtitle, text, div, p, chunk, ..., lexicon folder/entry/sense)
 */
bool M1UI::TreeDisplay::isTeiNode(M1Store::Item_lv2* p_vertex){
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
 * @brief creates an empty TEI text belonging to a work (to be called inside a Transaction)
 *
 * Same structure as the TEI importer produces: text --BLNGS--> work (text at the bottom of the work),
 * text --OWNS--> <div type="chapter" n="1"> --OWNS--> <head> --OWNS--> Characters chunk (p_head),
 * then, if p_with_para, <div> --OWNS--> <p> --OWNS--> Characters chunk "New Chunk"
 */
void M1UI::TreeDisplay::createEmptyText(M1Store::Item_lv2* p_work, const QString& p_title, const QString& p_head, bool p_with_para){
    using M1Store::InsertionPoint;

    // text root
    M1Store::Item_lv2* l_text = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_title);
    l_text->setType(M1Env::TEXT_SIID);
    l_text->linkTo(p_work, M1Env::BLNGS_SIID, InsertionPoint::at_top, InsertionPoint::at_bottom);

    // <div>
    M1Store::Item_lv2* l_div = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "type=[chapter] n=1");
    l_div->setType(M1Env::TEXT_DIV_SIID);
    l_text->linkTo(l_div, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);
    l_div->setFieldEdge("chapter", M1Env::TEI_TYPE_ATTR_SIID);
    l_div->setFieldEdge("1", M1Env::TEI_N_ATTR_SIID);

    // <head>
    M1Store::Item_lv2* l_head = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Heading");
    l_head->setType(M1Env::TEXT_CHUNK_SIID);
    l_head->setFieldEdge("head", M1Env::TEI_TAG_NAME_SIID);
    l_div->linkTo(l_head, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    M1Store::Item_lv2* l_head_chars = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, p_head);
    l_head_chars->setType(M1Env::TEXT_CHUNK_SIID);
    l_head_chars->setFieldEdge("Characters", M1Env::TEI_TAG_NAME_SIID);
    l_head->linkTo(l_head_chars, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    // optional first <p>
    if(!p_with_para) return;
    M1Store::Item_lv2* l_para = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "Paragraph 1");
    l_para->setType(M1Env::TEXT_PARA_SIID);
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
 * @brief M1UI::TreeDisplay::create_tei_work - context menu "Create New Work" on a non-TEI vertex
 *
 * Form: work title (label) + subtitle (TXTST vertex owned by the work) + "Create Empty Text" (text title + <head> title,
 * see createEmptyText()) + "Create Lexicon Folders" (same folders as the TEI importer creates, see TEIInterface::loadLexicon()).
 * The work is owned by the clicked vertex (unless it is the Works type vertex itself, which already lists it through ITO)
 */
void M1UI::TreeDisplay::create_tei_work(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_parent = m_target_for_menu_actions->myself();
    if(l_parent == nullptr || !l_parent->isFullVertex()) return;

    QDialog l_dialog(this);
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
    connect(l_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    connect(l_text_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    connect(l_head_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    connect(l_with_text, &QCheckBox::toggled, &l_dialog, [=, &l_dialog](bool p_checked){
        l_form->setRowVisible(l_text_title, p_checked);
        l_form->setRowVisible(l_head_title, p_checked);
        l_form->setRowVisible(l_with_para, p_checked);
        l_dialog.adjustSize();
        l_validate();
    });
    connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_title->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_title_text = l_title->text().trimmed();
    const QString l_subtitle_text = l_subtitle->text().trimmed();
    const bool l_create_text = l_with_text->isChecked();
    const QString l_text_title_text = l_text_title->text().trimmed();
    const QString l_head_title_text = l_head_title->text().trimmed();
    if(l_title_text.isEmpty() || (l_create_text && (l_text_title_text.isEmpty() || l_head_title_text.isEmpty()))) return;
    qCDebug(g_cat_tree_display) << "New work" << l_title_text << "under" << l_parent->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New work %1").arg(l_title_text));
        using M1Store::InsertionPoint;

        M1Store::Item_lv2* l_work = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_title_text);
        l_work->setType(M1Env::WORKS_SIID);
        if(l_parent->item_id() != M1Store::Item_lv2::getExisting(M1Env::WORKS_SIID)->item_id())
            l_parent->linkTo(l_work, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

        // lexicon folders: "Lexicon" FOLDR at the top of the work
        if(l_with_lexicon->isChecked()) M1Store::TEIInterface::createLexiconFolders(l_work);

        // subtitle: right below the auto edge, i.e. above the lexicon folder
        if(!l_subtitle_text.isEmpty()){
            M1Store::Item_lv2* l_sub = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_subtitle_text);
            l_sub->setType(M1Env::SUBTITLE_SIID);
            // descending edge (OWNS) below the auto edge of the work, ascending one (BLNGS) above that of the subtitle
            l_work->linkTo(l_sub, M1Env::OWNS_SIID, InsertionPoint::below_auto, InsertionPoint::at_top);
        }

        if(l_create_text) createEmptyText(l_work, l_text_title_text, l_head_title_text, l_with_para->isChecked());
    }
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::create_ai_chat - context menu "Create New AI Chat" on a non-TEI vertex (same rule as "Create New Work")
 *
 * Asks for the chat title, then creates the chat in the pre-launch state (see M1Store::AIChat::createChat()), owned by the
 * clicked vertex (unless it is the AI Chats type vertex itself, which already lists it through ITO).
 */
void M1UI::TreeDisplay::create_ai_chat(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_parent = m_target_for_menu_actions->myself();
    if(l_parent == nullptr || !l_parent->isFullVertex()) return;

    bool l_ok = false;
    const QString l_title = QInputDialog::getText(this, "New AI Chat", QString("Title of the new AI chat under \"%1\":").arg(l_parent->text()),
                                                  QLineEdit::Normal, QString(), &l_ok).trimmed();
    if(!l_ok || l_title.isEmpty()) return;
    qCDebug(g_cat_tree_display) << "New AI chat" << l_title << "under" << l_parent->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New AI chat %1").arg(l_title));
        M1Store::AIChat::createChat(l_parent, l_title);
    }
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::toggle_example_cycle - context menu "Select as Example Cycle" / "Remove from Example Cycles"
 * on a <div type="cycle">: adds the CYCEX type to the cycle or removes it (see M1Store::AIChat::setExampleCycle())
 */
void M1UI::TreeDisplay::toggle_example_cycle(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_div = m_target_for_menu_actions->myself();
    if(!M1Store::AIChat::isCycle(l_div)) return;
    const bool l_example = !M1Store::AIChat::isExampleCycle(l_div);
    {
        M1Store::Transaction l_archive_tx(QString(l_example ? "Select example cycle %1" : "Remove example cycle %1").arg(l_div->text()));
        M1Store::AIChat::setExampleCycle(l_div, l_example);
    }
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::create_tei_text - context menu "Create New Text" on a work: empty text (see createEmptyText())
 */
void M1UI::TreeDisplay::create_tei_text(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_work = m_target_for_menu_actions->myself();
    if(l_work == nullptr || !l_work->isFullVertex() || !l_work->isOfType(M1Env::WORKS_SIID)) return;

    QDialog l_dialog(this);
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
    connect(l_text_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    connect(l_head_title, &QLineEdit::textChanged, &l_dialog, l_validate);
    connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_text_title->setFocus();
    if(l_dialog.exec() != QDialog::Accepted) return;

    const QString l_text_title_text = l_text_title->text().trimmed();
    const QString l_head_title_text = l_head_title->text().trimmed();
    if(l_text_title_text.isEmpty() || l_head_title_text.isEmpty()) return;
    qCDebug(g_cat_tree_display) << "New text" << l_text_title_text << "in" << l_work->dbgShort();
    {
        M1Store::Transaction l_archive_tx(QString("New text %1").arg(l_text_title_text));
        createEmptyText(l_work, l_text_title_text, l_head_title_text, l_with_para->isChecked());
    }
    m_main_window->refresh();
}

/**
 * @brief M1UI::TreeDisplay::add_work_author - context menu "Add Author" on a work: work --Written by--> Person
 *
 * The Person is picked in a list of all the Person nodes (PERSN instances) that are not yet authors of the work, filtered
 * by a search text: every word of it must appear (case-insensitive) in the search string of the Person (label + fields,
 * see Item_lv2::updateSearchStringFromFields()), or in its label if it has none. Sequential search (no index yet)
 */
void M1UI::TreeDisplay::add_work_author(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_work = m_target_for_menu_actions->myself();
    if(l_work == nullptr || !l_work->isFullVertex() || !l_work->isOfType(M1Env::WORKS_SIID)) return;

    // current authors (excluded from the list)
    QSet<M1Env::ItemID> l_authors;
    for(M1Store::Item_lv2_iterator l_it = l_work->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::TEXT_WRITTEN_BY_SIID))
            l_authors.insert(l_it.at()->getTarget_lv2()->item_id());

    QDialog l_dialog(this);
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
            QString l_names = M1MidPlane::PersonInterp::namesText(l_person);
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
    connect(l_search, &QLineEdit::textChanged, &l_dialog, [=](const QString& p_text){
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
    connect(l_list, &QListWidget::itemSelectionChanged, &l_dialog, l_update);
    connect(l_list, &QListWidget::itemDoubleClicked, &l_dialog, [=, &l_dialog](){ if(l_ok->isEnabled()) l_dialog.accept(); });
    connect(l_buttons, &QDialogButtonBox::accepted, &l_dialog, &QDialog::accept);
    connect(l_buttons, &QDialogButtonBox::rejected, &l_dialog, &QDialog::reject);
    l_search->setFocus();
    if(l_dialog.exec() != QDialog::Accepted || !l_ok->isEnabled() || l_list->currentItem() == nullptr) return;

    M1Store::Item_lv2* l_person = M1Store::Item_lv2::getExisting(l_list->currentItem()->data(Qt::UserRole).value<M1Env::ItemID>());
    qCDebug(g_cat_tree_display) << "Add author" << l_person->dbgShort() << "to" << l_work->dbgShort();
    {
        M1Store::Transaction l_archive_tx("Add author");
        // same placement as the TEI importer (TEIInterface::linkTextToWork()): authors in order, below the auto edges
        l_work->linkTo(l_person, M1Env::TEXT_WRITTEN_BY_SIID, M1Store::InsertionPoint::at_bottom, M1Store::InsertionPoint::at_bottom);
    }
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

/**
 * @brief M1UI::TreeDisplay::import_tei_text - context menu "Import TEI XML Text" on a folder: selection of one or more
 * TEI files, then import (see MainWindow::importTeiFiles())
 */
void M1UI::TreeDisplay::import_tei_text(){
    if(m_target_for_menu_actions == nullptr) return;
    M1Store::Item_lv2* l_folder = m_target_for_menu_actions->myself();
    if(l_folder == nullptr || !l_folder->isFullVertex() || !l_folder->isOfType(M1Env::FOLDER_SIID)) return;

    // directory of the previous selection (this session)
    static QString ls_last_dir;
    const QStringList l_files = QFileDialog::getOpenFileNames(this, "Import TEI XML Text", ls_last_dir,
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
    m_main_window->importTeiFiles(l_folder, l_sorted);
}
