#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QHeaderView>
#include <QCheckBox>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QDateTime>
#include <QLoggingCategory>

#include "m1D_rollback_panel.h"

Q_LOGGING_CATEGORY(g_cat_rollback_panel, "rollback_panel")

namespace {
    const int ROLE_INDEX = Qt::UserRole;        ///< transaction index (0 = oldest), top-level items only
    const int ROLE_SEQ = Qt::UserRole + 1;      ///< transaction sequence number
    const int ROLE_OPEN_CLOSE = Qt::UserRole + 2;
}

M1UI::RollbackPanel::RollbackPanel(QWidget* p_parent) : QWidget(p_parent){
    QVBoxLayout* l_layout = new QVBoxLayout(this);

    QHBoxLayout* l_bar = new QHBoxLayout();
    // the list is only rebuilt on demand (rebuilding it after each commit made every tree open/close slow)
    QPushButton* l_refresh_btn = new QPushButton("Refresh", this);
    l_refresh_btn->setToolTip("Reload the list of the transactions of this session");
    l_bar->addWidget(l_refresh_btn);
    m_show_open_close = new QCheckBox("open/close", this);
    m_show_open_close->setChecked(false);
    m_show_open_close->setToolTip("Show the tree open/close transactions");
    l_bar->addWidget(m_show_open_close);
    l_bar->addStretch(1);
    m_selection_label = new QLabel(this);
    l_bar->addWidget(m_selection_label);
    m_rollback_btn = new QPushButton("Rollback", this);
    m_rollback_btn->setEnabled(false);
    l_bar->addWidget(m_rollback_btn);
    l_layout->addLayout(l_bar);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(3);
    m_tree->setHeaderLabels({"Date-time", "Transaction", "Summary"});
    m_tree->setUniformRowHeights(false);
    m_tree->setWordWrap(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setStretchLastSection(true);
    l_layout->addWidget(m_tree);

    connect(m_tree, &QTreeWidget::itemChanged, this, &RollbackPanel::itemChanged);
    connect(m_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* p_item){
        fillDetails(p_item);
        m_expanded.insert(p_item->data(0, ROLE_SEQ).toULongLong());
    });
    connect(m_tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* p_item){m_expanded.remove(p_item->data(0, ROLE_SEQ).toULongLong());});
    connect(m_show_open_close, &QCheckBox::toggled, this, &RollbackPanel::rebuild);
    connect(l_refresh_btn, &QPushButton::clicked, this, &RollbackPanel::rebuild);
    connect(m_rollback_btn, &QPushButton::clicked, this, [this](){
        if(m_select_from < 0) return;
        // the rollback undoes the N most recent transactions: the list must show exactly the current log, otherwise
        // transactions committed since the last refresh would be undone instead of the selected ones
        const int l_count = M1Store::Archive::transactionCount();
        if(l_count != m_count || (l_count > 0 && M1Store::Archive::transactionSeq(l_count - 1) != m_last_seq)){
            rebuild();
            QMessageBox::information(this, "Rollback", "The list was out of date and has been refreshed.\nPlease check the selection again.");
            return;
        }
        emit rollbackRequested(m_count - m_select_from);
    });

    rebuild();
}

/**
 * @brief rebuild the list from the archive log index (descriptions are cached by sequence number)
 */
void M1UI::RollbackPanel::rebuild(){
    const int l_count = M1Store::Archive::transactionCount();
    qCDebug(g_cat_rollback_panel) << "rebuild" << l_count << "transaction(s)";

    // the selection does not survive a change in the list (new commit or rollback)
    const quint64 l_last_seq = l_count > 0 ? M1Store::Archive::transactionSeq(l_count - 1) : 0;
    if(l_count != m_count || l_last_seq != m_last_seq) m_select_from = -1;
    m_count = l_count;
    m_last_seq = l_last_seq;

    // drop the descriptions of transactions no longer in the log
    QSet<quint64> l_present;
    for(int i = 0; i < l_count; i++) l_present.insert(M1Store::Archive::transactionSeq(i));
    for(auto l_it = m_cache.begin(); l_it != m_cache.end();)
        if(!l_present.contains(l_it.key())) l_it = m_cache.erase(l_it); else ++l_it;

    m_updating = true;
    m_tree->setUpdatesEnabled(false);
    m_tree->clear();
    const bool l_show_oc = m_show_open_close->isChecked();
    QList<QTreeWidgetItem*> l_items;
    QList<QTreeWidgetItem*> l_to_expand;
    for(int i = l_count - 1; i >= 0; i--){
        const quint64 l_seq = M1Store::Archive::transactionSeq(i);
        if(!m_cache.contains(l_seq)) m_cache.insert(l_seq, M1Store::Archive::describeTransaction(i));
        const M1Store::TxDescription& l_desc = m_cache[l_seq];

        QTreeWidgetItem* l_item = new QTreeWidgetItem();
        l_item->setText(0, l_desc.m_ok ? QDateTime::fromMSecsSinceEpoch(l_desc.m_timestamp_ms).toString("yyyy-MM-dd HH:mm:ss") : QString("?"));
        l_item->setText(1, l_desc.m_label);
        l_item->setText(2, l_desc.m_summary);
        l_item->setToolTip(2, l_desc.m_summary);
        l_item->setData(0, ROLE_INDEX, i);
        l_item->setData(0, ROLE_SEQ, l_seq);
        l_item->setData(0, ROLE_OPEN_CLOSE, l_desc.m_open_close);
        l_item->setFlags((l_item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsAutoTristate);
        l_item->setCheckState(0, Qt::Unchecked);
        // details (one line per item touched: tens of thousands for an import) are only created when the transaction is
        // expanded (see fillDetails()); until then, the expand arrow is shown without children
        if(!l_desc.m_details.isEmpty()) l_item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
        l_item->setHidden(l_desc.m_open_close && !l_show_oc);
        l_items.append(l_item);
        if(m_expanded.contains(l_seq)) l_to_expand.append(l_item);
    }
    m_tree->addTopLevelItems(l_items);
    for(QTreeWidgetItem* l_item : std::as_const(l_to_expand)){
        fillDetails(l_item);
        l_item->setExpanded(true);
    }
    m_tree->setUpdatesEnabled(true);
    m_updating = false;
    applySelection();
}

/**
 * @brief creates the detail lines of a transaction item (top-level), if not done yet
 */
void M1UI::RollbackPanel::fillDetails(QTreeWidgetItem* p_item){
    if(p_item->parent() != nullptr || p_item->childCount() > 0) return;
    const quint64 l_seq = p_item->data(0, ROLE_SEQ).toULongLong();
    if(!m_cache.contains(l_seq)) return;
    const bool l_updating = m_updating;
    m_updating = true;
    QList<QTreeWidgetItem*> l_children;
    for(const QString& l_line : m_cache[l_seq].m_details){
        QTreeWidgetItem* l_child = new QTreeWidgetItem();
        l_child->setText(0, l_line);
        l_child->setToolTip(0, l_line);
        l_child->setData(0, ROLE_SEQ, l_seq);
        l_children.append(l_child);
    }
    p_item->addChildren(l_children);
    for(QTreeWidgetItem* l_child : std::as_const(l_children)) l_child->setFirstColumnSpanned(true);
    m_updating = l_updating;
}

/**
 * @brief tick box handler: ticking selects this transaction and all newer ones; unticking deselects it and all older ones
 */
void M1UI::RollbackPanel::itemChanged(QTreeWidgetItem* p_item, int p_column){
    if(m_updating || p_column != 0 || p_item->parent() != nullptr) return;
    const int l_index = p_item->data(0, ROLE_INDEX).toInt();
    if(p_item->checkState(0) == Qt::Checked) m_select_from = l_index;
    else m_select_from = (l_index + 1 < m_count) ? l_index + 1 : -1;
    applySelection();
}

/// set the tick boxes and the selection label according to m_select_from
void M1UI::RollbackPanel::applySelection(){
    m_updating = true;
    int l_selected = 0, l_hidden = 0;
    for(int k = 0; k < m_tree->topLevelItemCount(); k++){
        QTreeWidgetItem* l_item = m_tree->topLevelItem(k);
        const bool l_on = m_select_from >= 0 && l_item->data(0, ROLE_INDEX).toInt() >= m_select_from;
        l_item->setCheckState(0, l_on ? Qt::Checked : Qt::Unchecked);
        if(l_on){
            l_selected++;
            if(l_item->isHidden()) l_hidden++;
        }
    }
    m_updating = false;

    if(l_selected == 0) m_selection_label->setText(m_count == 0 ? QString("no transaction in this session") : QString());
    else{
        QString l_text = QString("%1 transaction%2 selected").arg(l_selected).arg(l_selected > 1 ? "s" : "");
        if(l_hidden > 0) l_text += QString(" (incl. %1 hidden open/close)").arg(l_hidden);
        m_selection_label->setText(l_text);
    }
    m_rollback_btn->setEnabled(l_selected > 0);
}
