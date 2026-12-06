#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include "m1A_env.h"
#include "m1D_main_window.h"
#include "m1D_edit_panel.h"
#include "m1D_web_page.h"
#include "m1D_tree_display.h"
#include "m1D_fields_panel.h"
#include "m1D_rollback_panel.h"
#include "m1B_archive.h"

#include <QSplitter>
#include <QWebEngineView>
#include <QUrl>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QToolButton>
#include <QWebEnginePage>
#include <QTimer>
#include <functional>
#include <QJsonDocument>
#include <QJsonArray>
#include "m1C_interp.h"
#include <QIcon>
#include <QMessageBox>
#include <QProgressBar>
#include <QLabel>
#include <QPlainTextEdit>
#include <QFileInfo>
#include <QApplication>
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"

// g_cat_main_window
Q_LOGGING_CATEGORY(g_cat_main_window, "main_window")

void loadWords(){}

const int HTML_TAB_INDEX = 0;
const int INIT_SIZE_X = 1200;
const int INIT_SIZE_Y = 1000;

/**
 * @brief Internal links (host M1Env::INTERNAL_LINK_HOST) go to the callback, deferred (the handler may reload this very
 * page, which cannot be done from inside its navigation callback); the page does not navigate
 */
bool M1UI::WebPage::acceptNavigationRequest(const QUrl& p_url, NavigationType p_type, bool p_is_main_frame){
    if(p_url.host() == M1Env::INTERNAL_LINK_HOST){
        if(p_type == NavigationTypeLinkClicked)
            QTimer::singleShot(0, this, [this, p_url](){m_on_internal_link(p_url);});
        return false;
    }
    return QWebEnginePage::acceptNavigationRequest(p_url, p_type, p_is_main_frame);
}

M1UI::MainWindow::MainWindow(QWidget *p_parent) : QMainWindow(p_parent){
    this->resize(INIT_SIZE_X, INIT_SIZE_Y);

    m_central_widget = new QSplitter(this);
    m_central_widget->setObjectName("centralwidget");
    this->setCentralWidget(m_central_widget);

    QWidget* l_left_panel = new QWidget(m_central_widget);
    m_left_panel = l_left_panel;
    QVBoxLayout* l_panel_layout = new QVBoxLayout();
    l_left_panel->setLayout(l_panel_layout);
    m_central_widget->addWidget(l_left_panel);

    // controls on left tree view
    QWidget* l_buttons_bar = new QWidget(l_left_panel);
    l_panel_layout->addWidget(l_buttons_bar);
    QHBoxLayout* l_bar_layout = new QHBoxLayout();
    l_buttons_bar->setLayout(l_bar_layout);

    m_tree_display_left = new M1UI::TreeDisplay(l_left_panel, this);
    // Back / Home / Forward, Refresh, "fields" (the right tree has the same, see below)
    addTreeNavigation(l_buttons_bar, l_bar_layout, m_tree_display_left);
    // Drag & Drop behaviour (same order as M1UI::TreeDisplay::DropMode)
    QComboBox* l_dd_combo = new QComboBox(l_buttons_bar);
    l_dd_combo->addItem("Link");
    l_dd_combo->addItem("Move");
    l_dd_combo->addItem("Merge");
    l_dd_combo->setToolTip("Drag & Drop behaviour:\n"
                           "Link: new edge (of the selected type) to the dragged vertex\n"
                           "Move: the dragged edge is re-created from the drop place and deleted from the old one\n"
                           "Merge: the dragged vertex is merged into the vertex it is dropped on");
    l_bar_layout->addWidget(l_dd_combo);
    l_bar_layout->addStretch(1);

    QComboBox* l_et_combo = new QComboBox(l_left_panel);
    l_bar_layout->addWidget(l_et_combo);

    QComboBox* l_vt_combo = new QComboBox(l_left_panel);
    l_bar_layout->addWidget(l_vt_combo);

    for(const M1Store::SpecialItem* l_special : M1Store::StorageStatic::getSelectableEdgeTypes()) {
        qDebug() << l_special->mnemonic();
        l_et_combo->addItem(*M1Store::StorageStatic::getQIcon(l_special->specialId()), l_special->mnemonicAndLabel());
    }
    for(const M1Store::SpecialItem* l_special : M1Store::StorageStatic::getSelectableVertexTypes()) {
        //qDebug() << l_special->mnemonic();
        l_vt_combo->addItem(*M1Store::StorageStatic::getQIcon(l_special->specialId()), l_special->mnemonicAndLabel());
    }
    l_panel_layout->addWidget(l_buttons_bar);

    l_panel_layout->addWidget(m_tree_display_left);

    // footer: progress of long operations, e.g. TEI imports (hidden when idle, see showProgress())
    m_progress_footer = new QWidget(l_left_panel);
    QHBoxLayout* l_footer_layout = new QHBoxLayout();
    l_footer_layout->setContentsMargins(0, 0, 0, 0);
    m_progress_footer->setLayout(l_footer_layout);
    m_progress_label = new QLabel(m_progress_footer);
    l_footer_layout->addWidget(m_progress_label);
    m_progress_bar = new QProgressBar(m_progress_footer);
    m_progress_bar->setRange(0, 1000);
    l_footer_layout->addWidget(m_progress_bar, 1);
    l_panel_layout->addWidget(m_progress_footer);
    m_progress_footer->hide();

    m_tab_widget = new QTabWidget(m_central_widget);
    m_central_widget->addWidget(m_tab_widget);

    m_central_widget->setStretchFactor(0, 1);
    m_central_widget->setStretchFactor(1, 2);

    this->resize(INIT_SIZE_X, INIT_SIZE_Y);
    m_central_widget->setSizes(QList<int>() << INIT_SIZE_X/3 << 2*(INIT_SIZE_X/3) + INIT_SIZE_X%3);

    m_web_view = new QWebEngineView(m_central_widget);
    m_web_view->setPage(new M1UI::WebPage([this](const QUrl& p_url){internalLinkClicked(p_url);}, m_web_view));
    m_web_view->load(QUrl("https://www.deccanherald.com"));
    m_web_view->show();
    m_tab_widget->addTab(m_web_view, "HTML");

    // right tree: its own toolbar (navigation history, Refresh, "fields"); the Drag & Drop, new edge type and new
    // vertex type combos of the left toolbar apply to both trees
    QWidget* l_right_tree_panel = new QWidget(m_tab_widget);
    QVBoxLayout* l_right_tree_layout = new QVBoxLayout(l_right_tree_panel);
    l_right_tree_layout->setContentsMargins(0, 0, 0, 0);
    QWidget* l_right_bar = new QWidget(l_right_tree_panel);
    QHBoxLayout* l_right_bar_layout = new QHBoxLayout(l_right_bar);
    m_tree_display_right = new M1UI::TreeDisplay(l_right_tree_panel, this);
    addTreeNavigation(l_right_bar, l_right_bar_layout, m_tree_display_right);
    l_right_bar_layout->addStretch(1);
    l_right_tree_layout->addWidget(l_right_bar);
    l_right_tree_layout->addWidget(m_tree_display_right, 1);
    m_tab_widget->addTab(l_right_tree_panel, "Tree");

    // fields of the vertex highlighted in the left tree
    m_fields_panel = new M1UI::FieldsPanel(m_tab_widget);
    m_tab_widget->addTab(m_fields_panel, "fields");

    // transactions of the current session, with undo
    m_rollback_panel = new M1UI::RollbackPanel(m_tab_widget);
    m_tab_widget->addTab(m_rollback_panel, "Rollback");

    m_menubar = new QMenuBar(this);
    m_menubar->setObjectName("menubar");
    // m_menubar->setGeometry(QRect(0, 0, 800, 20));
    this->setMenuBar(m_menubar);

    m_statusbar = new QStatusBar(this);
    m_statusbar->setObjectName("statusbar");
    this->setStatusBar(m_statusbar);

    this->setWindowTitle(QCoreApplication::translate("m1 Main", "m1 Main", nullptr));
    QMetaObject::connectSlotsByName(this);

    QObject::connect(m_tree_display_left, &M1UI::TreeDisplay::emitHtml,
                     this, &MainWindow::htmlReceive);
    QObject::connect(m_tree_display_left, &M1UI::TreeDisplay::emitFocusedVertex,
                     m_fields_panel, &M1UI::FieldsPanel::setVertex);
    QObject::connect(m_fields_panel, &M1UI::FieldsPanel::fieldsSaved,
                     this, &MainWindow::fieldsSaved);
    for(M1UI::TreeDisplay* l_tree : {m_tree_display_left, m_tree_display_right}){
        QObject::connect(l_et_combo, &QComboBox::activated, l_tree, &M1UI::TreeDisplay::edgeTypeSelected);
        QObject::connect(l_vt_combo, &QComboBox::activated, l_tree, &M1UI::TreeDisplay::vertexTypeSelected);
    }
    QObject::connect(l_dd_combo, &QComboBox::currentIndexChanged,
                     m_tree_display_left, &M1UI::TreeDisplay::dropModeSelected);
    QObject::connect(l_dd_combo, &QComboBox::currentIndexChanged,
                     m_tree_display_right, &M1UI::TreeDisplay::dropModeSelected);
    QObject::connect(m_rollback_panel, &M1UI::RollbackPanel::rollbackRequested,
                     this, &MainWindow::rollback);

    // this->setMouseTracking(true);

    m_tree_display_left->setFocus();

    setAttribute(Qt::WA_AcceptDrops, false);
    setAttribute(Qt::WA_AcceptDrops, true);
}

/**
 * @brief Navigation controls of a tree display, added to its toolbar: Back / Home / Forward (icons only, labels as
 * tooltips, enabled according to the tree's own history, see TreeDisplay::historyChanged()), "Refresh" (whole window,
 * see refresh()) and the "fields" tick box (all edges, or only full edges leading to full vertices, in this tree only)
 * @param p_bar the toolbar widget (parent of the controls)
 * @param p_bar_layout its layout
 * @param p_tree the tree display the controls act on
 */
void M1UI::MainWindow::addTreeNavigation(QWidget* p_bar, QHBoxLayout* p_bar_layout, M1UI::TreeDisplay* p_tree){
    QToolButton* l_back_btn = new QToolButton(p_bar);
    l_back_btn->setIcon(QIcon(M1Env::BACK_ICON_PATH));
    l_back_btn->setToolTip("Back");
    l_back_btn->setEnabled(false);
    p_bar_layout->addWidget(l_back_btn);
    QToolButton* l_home_btn = new QToolButton(p_bar);
    l_home_btn->setIcon(QIcon(M1Env::HOME_ICON_PATH));
    l_home_btn->setToolTip("Home");
    p_bar_layout->addWidget(l_home_btn);
    QToolButton* l_forward_btn = new QToolButton(p_bar);
    l_forward_btn->setIcon(QIcon(M1Env::FORWARD_ICON_PATH));
    l_forward_btn->setToolTip("Forward");
    l_forward_btn->setEnabled(false);
    p_bar_layout->addWidget(l_forward_btn);
    QPushButton* l_refresh_btn = new QPushButton("Refresh", p_bar);
    p_bar_layout->addWidget(l_refresh_btn);
    QCheckBox* l_fields_check = new QCheckBox("fields", p_bar);
    l_fields_check->setChecked(p_tree->showFields());
    p_bar_layout->addWidget(l_fields_check);

    QObject::connect(l_home_btn, &QToolButton::clicked, p_tree, &M1UI::TreeDisplay::goHome);
    QObject::connect(l_back_btn, &QToolButton::clicked, p_tree, &M1UI::TreeDisplay::goBack);
    QObject::connect(l_forward_btn, &QToolButton::clicked, p_tree, &M1UI::TreeDisplay::goForward);
    QObject::connect(p_tree, &M1UI::TreeDisplay::historyChanged, this,
                     [l_back_btn, l_forward_btn](bool p_can_go_back, bool p_can_go_forward){
        l_back_btn->setEnabled(p_can_go_back);
        l_forward_btn->setEnabled(p_can_go_forward);
    });
    QObject::connect(l_refresh_btn, &QPushButton::clicked, this, &MainWindow::refresh);
    QObject::connect(l_fields_check, &QCheckBox::toggled, this, [this, p_tree](bool p_checked){
        p_tree->setShowFields(p_checked);
        refresh();
    });
}

/**
 * @brief [slot] the edit panel shown in the Edit tab works (or no longer): left panel and other tabs disabled meanwhile
 * (see EditPanel::busyChanged())
 * @param p_busy true while it works
 */
void M1UI::MainWindow::editPanelBusy(bool p_busy){
    m_left_panel->setEnabled(!p_busy);
    for(int i = 0; i < m_tab_widget->count(); i++)
        if(m_tab_widget->widget(i) != m_edit_widget) m_tab_widget->setTabEnabled(i, !p_busy);
    if(p_busy && m_edit_widget != nullptr) m_tab_widget->setCurrentWidget(m_edit_widget);
}

/**
 * @brief Takes the current edit widget out of the tabs (not deleted: it belongs to its Interp), e.g. before an operation
 * that may change or release the items it shows
 */
void M1UI::MainWindow::releaseEditWidget(){
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
    }
    m_edit_widget = nullptr;
}

void M1UI::MainWindow::purge(){
    qCDebug(g_cat_tmp_spotlight) << "PURGE";
    m_tree_display_left->purge();
    m_tree_display_right->purge();
}

/*
void M1UI::MainWindow::mouseMoveEvent(QMouseEvent *p_event){
    qCDebug(g_cat_main_window) << QString("mouse move event") << p_event->position();
}*/

void M1UI::MainWindow::htmlReceive(const QString& p_html){
    // printf("%s\n", p_html.toUtf8().constData());
    M1_FUNC_ENTRY(g_cat_tmp_spotlight, QString("Html: %1").arg(p_html.length()));
    qCDebug(g_cat_tmp_spotlight).noquote() << p_html;

    if(p_html.left(4) == "http")
        m_web_view->setUrl(QUrl(p_html));
    else
        m_web_view->setHtml(p_html);

    m_tab_widget->setCurrentIndex(HTML_TAB_INDEX);
    M1_FUNC_EXIT
}

/**
 * @brief updates the HTML view without making the HTML tab current (e.g. after a save from the Edit tab)
 */
void M1UI::MainWindow::setHtmlNoTabSwitch(const QString& p_html){
    if(p_html.left(4) == "http")
        m_web_view->setUrl(QUrl(p_html));
    else
        m_web_view->setHtml(p_html);
}

/**
 * @brief [slot] new edit widget (row clicked in the left tree): replaces the previous one in the Edit tab
 *
 * An EditPanel gives its own tab title, may ask to become the current tab, locks the rest of the window while it works
 * (busyChanged()) and gets the trees rebuilt after a change of the graph (graphChanged()), the Edit tab staying as it is
 * @param p_edit_widget the widget
 */
void M1UI::MainWindow::editReceive(QWidget *p_edit_widget){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Item"));

    // remove the previous edit widget's tab (found by pointer, so that the other tabs are never affected)
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
        if(qobject_cast<M1UI::EditPanel*>(m_edit_widget) != nullptr) m_edit_widget->disconnect(this);
    }
    m_edit_widget = p_edit_widget;
    M1UI::EditPanel* l_panel = qobject_cast<M1UI::EditPanel*>(p_edit_widget);
    m_tab_widget->addTab(p_edit_widget, l_panel != nullptr ? l_panel->tabTitle() : QString("Edit"));
    if(l_panel != nullptr){
        QObject::connect(l_panel, &M1UI::EditPanel::busyChanged, this, &MainWindow::editPanelBusy);
        QObject::connect(l_panel, &M1UI::EditPanel::graphChanged, this, &MainWindow::refreshTrees);
        if(l_panel->wantsFocus()) m_tab_widget->setCurrentWidget(l_panel);
    }

    qCDebug(g_cat_main_window) << QString("p_edit_widget geometry") << p_edit_widget->geometry();
    M1_FUNC_EXIT
}

/**
 * @brief [slot] fields have been modified in the "fields" tab --> refresh the left tree (fields may have been added/removed)
 */
void M1UI::MainWindow::fieldsSaved(){
    M1_FUNC_ENTRY(g_cat_main_window, QString("fields saved --> tree refresh"));
    M1Store::Item_lv2* l_vertex = m_fields_panel->vertex();
    M1MidPlane::Interp::invalidateAllCaches();
    M1UI::TreeRow::invalidateAllCaches();
    m_tree_display_left->gotoVertex(nullptr);
    // the tree rebuild may have moved the focus to another row --> keep editing the same vertex
    if(m_fields_panel->vertex() != l_vertex) m_fields_panel->setVertex(l_vertex);
    M1_FUNC_EXIT
}

/**
 * @brief [slot] "Refresh" button: completely clear the Interp cache and regenerate the left tree
 */
void M1UI::MainWindow::refresh(){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Refresh"));
    // the current edit widget may belong to an Interp that is about to be released --> take it out of the tabs
    // (not deleted, consistent with editReceive(); the Interp may still hold pointers to it)
    releaseEditWidget();
    M1Store::Item_lv2* l_vertex = m_fields_panel->vertex();
    M1MidPlane::Interp::clearCache();
    M1UI::TreeRow::invalidateAllCaches();
    // rebuild from the same root: new TreeRows --> new Interps; the old ones are released with the old rows
    m_tree_display_left->gotoVertex(nullptr);
    m_tree_display_right->gotoVertex(nullptr);
    m_fields_panel->setVertex(l_vertex);
    M1_FUNC_EXIT
}

/**
 * @brief [slot] Rollback button of the "Rollback" tab: confirmation, undo of the p_count most recent transactions,
 * then full refresh (the tree root and the "fields" vertex are reset if they no longer exist)
 * @param p_count number of transactions to undo
 */
/**
 * @brief [slot] rebuild both trees after a structural change of the graph made from the Edit tab (TEI editor).
 * Unlike refresh(), the Edit tab is left untouched and the current tab is not changed
 */
void M1UI::MainWindow::refreshTrees(){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Refresh trees"));
    M1MidPlane::Interp::invalidateAllCaches();
    M1UI::TreeRow::invalidateAllCaches();
    m_tree_display_left->gotoVertex(nullptr);
    m_tree_display_right->gotoVertex(nullptr);
    M1_FUNC_EXIT
}

void M1UI::MainWindow::rollback(int p_count){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Rollback %1 transaction(s)").arg(p_count));
    QString l_question = QString("Undo the %1 most recent transaction%2?\n\nThis cannot be redone.")
                             .arg(p_count).arg(p_count > 1 ? "s" : "");
    if(m_edit_widget != nullptr && m_tab_widget->indexOf(m_edit_widget) >= 0)
        l_question += "\nThe Edit tab will be closed (unsaved changes are lost).";
    if(QMessageBox::question(this, "Rollback", l_question) != QMessageBox::Yes){
        M1_FUNC_EXIT
        return;
    }

    // the Edit tab may show items that are about to disappear
    releaseEditWidget();

    const QString l_error = M1Store::Archive::rollback(p_count);
    if(!l_error.isEmpty()) QMessageBox::warning(this, "Rollback", l_error);

    // pointers held by the UI may designate vertices created by the rolled-back transactions
    m_tree_display_left->ensureValidRoot();
    m_tree_display_right->ensureValidRoot();
    if(!M1Store::Archive::vertexAlive(m_fields_panel->vertex())) m_fields_panel->setVertex(nullptr);
    refresh();
    // the Rollback tab is not rebuilt automatically: the rolled-back transactions must disappear from it
    m_rollback_panel->rebuild();
    M1_FUNC_EXIT
}

/**
 * @brief click on an internal link of the HTML view:
 * - https://m1.invalid/item/<ItemID>: go to that vertex in the left tree, with the usual consequences (history, right-hand panels)
 * - https://m1.invalid/<action>/<ItemID>/<args...>: handled by the item's Interp (Interp::internalLink()), which gives an
 *   element of the current page and the HTML replacing it (in place, the page is not reloaded), e.g. the "Next 10
 *   occurrences" link of a lexicon entry's page
 */
void M1UI::MainWindow::internalLinkClicked(const QUrl& p_url){
    const QStringList l_parts = p_url.path().split('/', Qt::SkipEmptyParts);
    if(l_parts.size() < 2) return;
    bool l_ok = false;
    const M1Env::ItemID l_id = l_parts[1].toULongLong(&l_ok);
    if(!l_ok || !M1Store::Archive::itemAlive(l_id)) return;
    M1Store::Item_lv2* l_vertex = M1Store::Item_lv2::getExisting(l_id);
    if(!M1Store::Archive::vertexAlive(l_vertex)) return;

    if(l_parts.size() == 2 && l_parts[0] == "item")
        m_tree_display_left->gotoVertexAndShow(l_vertex);
    else{
        // any other action: handled by the item's Interp, which gives an element of the page and its replacement
        QString l_element_id, l_html;
        if(!M1MidPlane::Interp::getInterp(l_vertex)->internalLink(l_parts[0], l_parts.mid(2), l_element_id, l_html)) return;
        // both passed as JSON string literals (array of 2) --> no escaping issue
        const QString l_js_array = QString::fromUtf8(QJsonDocument(QJsonArray{l_element_id, l_html}).toJson(QJsonDocument::Compact));
        m_web_view->page()->runJavaScript(
            QString("(function(){var a = %1; var e = document.getElementById(a[0]); if(e) e.outerHTML = a[1];})();").arg(l_js_array));
    }
}

M1UI::MainWindow::~MainWindow(){
    printf("MainWindow::~MainWindow()\n");
}

void M1UI::MainWindow::closeEvent(QCloseEvent *event){
    printf("MainWindow::closeEvent()\n");
}

/**
 * @brief Shows (or updates) the progress footer of the left panel, for a long operation. Events are processed (user input
 * excluded), so that the footer is repainted
 * @param p_label what is being done
 * @param p_fraction [0, 1] part already done
 */
void M1UI::MainWindow::showProgress(const QString& p_label, double p_fraction){
    m_progress_label->setText(p_label);
    m_progress_bar->setValue(int(std::clamp(p_fraction, 0.0, 1.0) * 1000));
    m_progress_footer->show();
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

/**
 * @brief Hides the progress footer (end of the long operation, see showProgress())
 */
void M1UI::MainWindow::hideProgress(){
    m_progress_bar->setValue(1000);
    m_progress_footer->hide();
}

/**
 * @brief appends warnings to the warnings tab (created if needed, titled p_tab_title) and makes it current
 * @param p_tab_title title of the tab (e.g. "Import warnings")
 * @param p_warnings the warnings
 */
void M1UI::MainWindow::addWarnings(const QString& p_tab_title, const QStringList& p_warnings){
    if(m_warnings_widget == nullptr){
        m_warnings_widget = new QWidget(m_tab_widget);
        QVBoxLayout* l_layout = new QVBoxLayout();
        m_warnings_widget->setLayout(l_layout);
        m_warnings_text = new QPlainTextEdit(m_warnings_widget);
        m_warnings_text->setReadOnly(true);
        m_warnings_text->setLineWrapMode(QPlainTextEdit::NoWrap);
        l_layout->addWidget(m_warnings_text);
        QPushButton* l_ack = new QPushButton("Acknowledge", m_warnings_widget);
        l_layout->addWidget(l_ack, 0, Qt::AlignRight);
        QObject::connect(l_ack, &QPushButton::clicked, this, &MainWindow::acknowledgeWarnings);
        m_tab_widget->addTab(m_warnings_widget, p_tab_title);
    }
    else m_tab_widget->setTabText(m_tab_widget->indexOf(m_warnings_widget), p_tab_title);
    for(const QString& l_warning : p_warnings) m_warnings_text->appendPlainText(l_warning);
    m_tab_widget->setCurrentWidget(m_warnings_widget);
}

/**
 * @brief "Acknowledge" button of the warnings tab: the tab disappears
 */
void M1UI::MainWindow::acknowledgeWarnings(){
    if(m_warnings_widget == nullptr) return;
    int l_index = m_tab_widget->indexOf(m_warnings_widget);
    if(l_index >= 0) m_tab_widget->removeTab(l_index);
    m_warnings_widget->deleteLater();
    m_warnings_widget = nullptr;
    m_warnings_text = nullptr;
}
