#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include "m1A_env.h"
#include "m1D_main_window.h"
#include "m1D_aichat_panel.h"
#include "m1B_aichat.h"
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
#include "m1B_tei_interface.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"

// g_cat_main_window
Q_LOGGING_CATEGORY(g_cat_main_window, "main_window")

void loadWords(){}

const int HTML_TAB_INDEX = 0;
const int INIT_SIZE_X = 1200;
const int INIT_SIZE_Y = 1000;

namespace {
/**
 * @brief page of the HTML view: clicks on internal links (host M1Env::INTERNAL_LINK_HOST) are handed to a callback
 * instead of being followed; every other navigation proceeds normally
 */
class M1WebPage : public QWebEnginePage {
    std::function<void(const QUrl&)> m_on_internal_link;
public:
    M1WebPage(std::function<void(const QUrl&)> p_on_internal_link, QObject* p_parent) :
        QWebEnginePage(p_parent), m_on_internal_link(p_on_internal_link) {}
protected:
    bool acceptNavigationRequest(const QUrl& p_url, NavigationType p_type, bool p_is_main_frame) override {
        if(p_url.host() == M1Env::INTERNAL_LINK_HOST){
            // deferred: the handler reloads this very page (setHtml) -- not from inside its navigation callback
            if(p_type == NavigationTypeLinkClicked)
                QTimer::singleShot(0, this, [this, p_url](){m_on_internal_link(p_url);});
            return false;
        }
        return QWebEnginePage::acceptNavigationRequest(p_url, p_type, p_is_main_frame);
    }
};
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

    // navigation history of the left tree: icons only, labels as tooltips
    QToolButton* l_back_btn = new QToolButton(l_buttons_bar);
    l_back_btn->setIcon(QIcon(M1Env::BACK_ICON_PATH));
    l_back_btn->setToolTip("Back");
    l_back_btn->setEnabled(false);
    l_bar_layout->addWidget(l_back_btn);
    QToolButton* l_home_btn = new QToolButton(l_buttons_bar);
    l_home_btn->setIcon(QIcon(M1Env::HOME_ICON_PATH));
    l_home_btn->setToolTip("Home");
    l_bar_layout->addWidget(l_home_btn);
    QToolButton* l_forward_btn = new QToolButton(l_buttons_bar);
    l_forward_btn->setIcon(QIcon(M1Env::FORWARD_ICON_PATH));
    l_forward_btn->setToolTip("Forward");
    l_forward_btn->setEnabled(false);
    l_bar_layout->addWidget(l_forward_btn);
    QPushButton* l_refresh_btn = new QPushButton("Refresh", l_buttons_bar);
    l_bar_layout->addWidget(l_refresh_btn);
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
    QCheckBox* l_fields_check = new QCheckBox("fields", l_buttons_bar);
    l_fields_check->setChecked(true);
    l_bar_layout->addWidget(l_fields_check);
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

    m_tree_display_left = new M1UI::TreeDisplay(l_left_panel, this);
    l_panel_layout->addWidget(m_tree_display_left);

    // footer: progress of TEI imports (hidden when idle)
    m_import_footer = new QWidget(l_left_panel);
    QHBoxLayout* l_footer_layout = new QHBoxLayout();
    l_footer_layout->setContentsMargins(0, 0, 0, 0);
    m_import_footer->setLayout(l_footer_layout);
    m_import_label = new QLabel(m_import_footer);
    l_footer_layout->addWidget(m_import_label);
    m_import_progress = new QProgressBar(m_import_footer);
    m_import_progress->setRange(0, 1000);
    l_footer_layout->addWidget(m_import_progress, 1);
    l_panel_layout->addWidget(m_import_footer);
    m_import_footer->hide();

    m_tab_widget = new QTabWidget(m_central_widget);
    m_central_widget->addWidget(m_tab_widget);

    m_central_widget->setStretchFactor(0, 1);
    m_central_widget->setStretchFactor(1, 2);

    this->resize(INIT_SIZE_X, INIT_SIZE_Y);
    m_central_widget->setSizes(QList<int>() << INIT_SIZE_X/3 << 2*(INIT_SIZE_X/3) + INIT_SIZE_X%3);

    m_web_view = new QWebEngineView(m_central_widget);
    m_web_view->setPage(new M1WebPage([this](const QUrl& p_url){internalLinkClicked(p_url);}, m_web_view));
    m_web_view->load(QUrl("https://www.deccanherald.com"));
    m_web_view->show();
    m_tab_widget->addTab(m_web_view, "HTML");

    m_tree_display_right = new M1UI::TreeDisplay(m_central_widget, this);
    m_tab_widget->addTab(m_tree_display_right, "Tree");

    // fields of the vertex highlighted in the left tree
    m_fields_panel = new M1UI::FieldsPanel(m_tab_widget);
    m_tab_widget->addTab(m_fields_panel, "fields");

    // transactions of the current session, with undo
    m_rollback_panel = new M1UI::RollbackPanel(m_tab_widget);
    m_tab_widget->addTab(m_rollback_panel, "Rollback");

    // AI chats (added to the tabs when an AI chat is selected, see focusedVertex())
    m_aichat_panel = new M1UI::AIChatPanel(m_tab_widget);
    m_aichat_panel->hide();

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
    QObject::connect(m_tree_display_left, &M1UI::TreeDisplay::emitFocusedVertex,
                     this, &MainWindow::focusedVertex);
    QObject::connect(m_aichat_panel, &M1UI::AIChatPanel::busyChanged, this, &MainWindow::aichatBusy);
    QObject::connect(m_aichat_panel, &M1UI::AIChatPanel::graphChanged, this, [this](){
        m_keep_chat_tab = true;
        refreshTrees();
        m_keep_chat_tab = false;
    });
    QObject::connect(l_et_combo, &QComboBox::activated,
                     m_tree_display_left, &M1UI::TreeDisplay::edgeTypeSelected);
    QObject::connect(l_vt_combo, &QComboBox::activated,
                     m_tree_display_left, &M1UI::TreeDisplay::vertexTypeSelected);
    QObject::connect(l_home_btn, &QToolButton::clicked,
                     m_tree_display_left, &M1UI::TreeDisplay::goHome);
    QObject::connect(l_back_btn, &QToolButton::clicked,
                     m_tree_display_left, &M1UI::TreeDisplay::goBack);
    QObject::connect(l_forward_btn, &QToolButton::clicked,
                     m_tree_display_left, &M1UI::TreeDisplay::goForward);
    QObject::connect(m_tree_display_left, &M1UI::TreeDisplay::historyChanged, this,
                     [l_back_btn, l_forward_btn](bool p_can_go_back, bool p_can_go_forward){
        l_back_btn->setEnabled(p_can_go_back);
        l_forward_btn->setEnabled(p_can_go_forward);
    });
    QObject::connect(l_dd_combo, &QComboBox::currentIndexChanged,
                     m_tree_display_left, &M1UI::TreeDisplay::dropModeSelected);
    QObject::connect(l_dd_combo, &QComboBox::currentIndexChanged,
                     m_tree_display_right, &M1UI::TreeDisplay::dropModeSelected);
    QObject::connect(l_refresh_btn, &QPushButton::clicked,
                     this, &MainWindow::refresh);
    QObject::connect(m_rollback_panel, &M1UI::RollbackPanel::rollbackRequested,
                     this, &MainWindow::rollback);
    // "fields" tick box: show all edges or only full edges leading to full vertices, then full refresh
    QObject::connect(l_fields_check, &QCheckBox::toggled, this, [this](bool p_checked){
        m_tree_display_left->setShowFields(p_checked);
        refresh();
    });

    // this->setMouseTracking(true);

    m_tree_display_left->setFocus();

    setAttribute(Qt::WA_AcceptDrops, false);
    setAttribute(Qt::WA_AcceptDrops, true);
}

/**
 * @brief [slot] vertex selected in the left tree: an AI chat --> "AI Chat" tab shown (and made current), anything else
 * --> tab removed. Nothing changes while the tab awaits an answer, or during a refresh it requested
 * @param p_vertex the vertex
 */
void M1UI::MainWindow::focusedVertex(M1Store::Item_lv2* p_vertex){
    if(m_aichat_panel->isBusy()) return;
    const int l_index = m_tab_widget->indexOf(m_aichat_panel);
    if(M1Store::AIChat::isChat(p_vertex)){
        m_aichat_panel->setChat(p_vertex);
        if(l_index < 0) m_tab_widget->addTab(m_aichat_panel, "AI Chat");
        m_tab_widget->setCurrentWidget(m_aichat_panel);
    }
    else if(!m_keep_chat_tab && l_index >= 0){
        m_aichat_panel->setChat(nullptr);
        m_tab_widget->removeTab(l_index);
    }
}

/**
 * @brief [slot] the AI Chat tab awaits an answer (or no longer): left tree and other tabs disabled meanwhile
 * @param p_busy true while waiting
 */
void M1UI::MainWindow::aichatBusy(bool p_busy){
    m_left_panel->setEnabled(!p_busy);
    for(int i = 0; i < m_tab_widget->count(); i++)
        if(m_tab_widget->widget(i) != m_aichat_panel) m_tab_widget->setTabEnabled(i, !p_busy);
    if(p_busy) m_tab_widget->setCurrentWidget(m_aichat_panel);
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

void M1UI::MainWindow::editReceive(QWidget *p_edit_widget){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Item"));

    // remove the previous edit widget's tab (found by pointer, so that the other tabs are never affected)
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
    }
    m_edit_widget = p_edit_widget;
    m_tab_widget->addTab(p_edit_widget, "Edit");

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
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
        m_edit_widget = nullptr;
    }
    M1Store::Item_lv2* l_vertex = m_fields_panel->vertex();
    M1MidPlane::Interp::clearCache();
    M1UI::TreeRow::invalidateAllCaches();
    // rebuild from the same root: new TreeRows --> new Interps; the old ones are released with the old rows
    m_tree_display_left->gotoVertex(nullptr);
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
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
        m_edit_widget = nullptr;
    }

    const QString l_error = M1Store::Archive::rollback(p_count);
    if(!l_error.isEmpty()) QMessageBox::warning(this, "Rollback", l_error);

    // pointers held by the UI may designate vertices created by the rolled-back transactions
    m_tree_display_left->ensureValidRoot();
    if(!M1Store::Archive::vertexAlive(m_fields_panel->vertex())) m_fields_panel->setVertex(nullptr);
    refresh();
    // the Rollback tab is not rebuilt automatically: the rolled-back transactions must disappear from it
    m_rollback_panel->rebuild();
    M1_FUNC_EXIT
}

/**
 * @brief click on an internal link of the HTML view:
 * - https://m1.invalid/item/<ItemID>: go to that vertex in the left tree, with the usual consequences (history, right-hand panels)
 * - https://m1.invalid/occurrences/<entry ItemID>/<start>: replace the "Next 10 occurrences" link of a lexicon entry's page
 *   with the next occurrence paragraphs (in place, the page is not reloaded)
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
    else if(l_parts.size() == 3 && l_parts[0] == "occurrences"){
        const int l_start = l_parts[2].toInt(&l_ok);
        auto l_entry = std::dynamic_pointer_cast<M1MidPlane::LexiconEntryInterp>(M1MidPlane::Interp::getInterp(l_vertex));
        if(!l_ok || l_entry == nullptr) return;
        // the fragment is passed as a JSON string literal (array of 1) --> no escaping issue
        const QString l_js_string = QString::fromUtf8(QJsonDocument(QJsonArray{l_entry->occurrencesHtml(l_start)}).toJson(QJsonDocument::Compact));
        m_web_view->page()->runJavaScript(
            QString("(function(){var e = document.getElementById('m1-more-occ'); if(e) e.outerHTML = %1[0];})();").arg(l_js_string));
    }
}

M1UI::MainWindow::~MainWindow(){
    printf("MainWindow::~MainWindow()\n");
}

void M1UI::MainWindow::closeEvent(QCloseEvent *event){
    printf("MainWindow::closeEvent()\n");
}

/**
 * @brief import of TEI XML files (as the -t option) from a folder's context menu, with progress in the left panel's footer
 *
 * One transaction per file (each import can be undone from the Rollback tab). The Work of each imported file is placed
 * under p_folder (folder --OWNS--> Work, if not there already). Warnings go to the "Import warnings" tab. On a blocking
 * error, the failed file's partial data is rolled back, the files already imported are kept, the remaining ones are not
 * imported, and the error is shown in a pop-up
 *
 * @param p_folder the folder whose context menu was used
 * @param p_files the TEI files, in import order
 */
void M1UI::MainWindow::importTeiFiles(M1Store::Item_lv2* p_folder, const QStringList& p_files){
    M1_FUNC_ENTRY(g_cat_main_window, QString("Import of %1 TEI file(s)").arg(p_files.size()))
    if(p_folder == nullptr || p_files.isEmpty()){
        M1_FUNC_EXIT
        return;
    }
    // the Edit tab may show items affected by the import (and would be released by the final refresh anyway)
    if(m_edit_widget != nullptr){
        int l_index = m_tab_widget->indexOf(m_edit_widget);
        if(l_index >= 0) m_tab_widget->removeTab(l_index);
        m_edit_widget = nullptr;
    }

    const int l_n = p_files.size();
    m_import_progress->setValue(0);
    m_import_footer->show();
    QApplication::setOverrideCursor(Qt::WaitCursor);

    QStringList l_warnings;
    QString l_error;
    int l_done = 0;
    for(int l_i = 0; l_i < l_n; l_i++){
        const QString l_path = p_files[l_i];
        const QString l_name = QFileInfo(l_path).fileName();
        m_import_label->setText(QString("Importing %1/%2: %3").arg(l_i + 1).arg(l_n).arg(l_name));
        m_import_progress->setValue(l_i * 1000 / l_n);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        M1Store::TEIInterface::setProgressCallback([this, l_i, l_n](double p_fraction){
            m_import_progress->setValue(int((l_i + std::clamp(p_fraction, 0.0, 1.0)) * 1000 / l_n));
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        });

        const int l_tx_before = M1Store::Archive::transactionCount();
        try{
            M1Store::Transaction l_archive_tx(QString("Import TEI %1").arg(l_name));
            M1Store::TEIInterface::loadTeiGeneric(l_path);
            // the Work under the folder, once
            M1Store::Item_lv2* l_work = M1Store::TEIInterface::lastWork();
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
        for(const QString& l_warning : M1Store::TEIInterface::warnings())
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
    M1Store::TEIInterface::setProgressCallback(nullptr);
    m_import_progress->setValue(1000);
    QApplication::restoreOverrideCursor();
    m_import_footer->hide();

    refresh();
    if(!l_warnings.isEmpty()) addImportWarnings(l_warnings);
    if(!l_error.isEmpty()) QMessageBox::critical(this, "Import TEI XML Text", l_error);
    else m_statusbar->showMessage(QString("%1 TEI file(s) imported").arg(l_done), 10000);
    M1_FUNC_EXIT
}

/**
 * @brief appends warnings to the "Import warnings" tab (created if needed) and makes it current
 */
void M1UI::MainWindow::addImportWarnings(const QStringList& p_warnings){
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
        m_tab_widget->addTab(m_warnings_widget, "Import warnings");
    }
    for(const QString& l_warning : p_warnings) m_warnings_text->appendPlainText(l_warning);
    m_tab_widget->setCurrentWidget(m_warnings_widget);
}

/**
 * @brief "Acknowledge" button of the "Import warnings" tab: the tab disappears
 */
void M1UI::MainWindow::acknowledgeWarnings(){
    if(m_warnings_widget == nullptr) return;
    int l_index = m_tab_widget->indexOf(m_warnings_widget);
    if(l_index >= 0) m_tab_widget->removeTab(l_index);
    m_warnings_widget->deleteLater();
    m_warnings_widget = nullptr;
    m_warnings_text = nullptr;
}
