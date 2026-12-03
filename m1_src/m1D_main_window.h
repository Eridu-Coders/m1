#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QWidget>
#include <QtWidgets/QSplitter>
#include <QWebEngineView>
#include <QTabWidget>


class QProgressBar;
class QLabel;
class QPlainTextEdit;

namespace M1Store{ class Item_lv2; }

namespace M1UI{

class TreeDisplay;
class FieldsPanel;
class RollbackPanel;
class AIChatPanel;

class MainWindow: public QMainWindow {
    Q_OBJECT
private:
    QWebEngineView* m_web_view;
    QSplitter *m_central_widget;
    QMenuBar *m_menubar;
    QStatusBar *m_statusbar;

    QTabWidget *m_tab_widget;

    M1UI::TreeDisplay* m_tree_display_left;
    M1UI::TreeDisplay* m_tree_display_right;
    M1UI::FieldsPanel* m_fields_panel;
    M1UI::RollbackPanel* m_rollback_panel;
    QWidget* m_left_panel = nullptr;            ///< left side (toolbar + tree + import footer)
    M1UI::AIChatPanel* m_aichat_panel = nullptr;///< "AI Chat" tab, in the tabs only while an AI chat is selected
    bool m_keep_chat_tab = false;               ///< refresh requested by the AI Chat tab: the tab stays
    void focusedVertex(M1Store::Item_lv2* p_vertex);
    void aichatBusy(bool p_busy);
    QWidget* m_edit_widget = nullptr;   ///< current "Edit" tab widget (replaced on each emitEdit)

    // TEI import from a folder's context menu (see importTeiFiles())
    QWidget* m_import_footer = nullptr;             ///< footer of the left panel: label + progress bar (hidden when idle)
    QLabel* m_import_label = nullptr;
    QProgressBar* m_import_progress = nullptr;
    QWidget* m_warnings_widget = nullptr;           ///< "Import warnings" tab (nullptr when not shown)
    QPlainTextEdit* m_warnings_text = nullptr;
    void addImportWarnings(const QStringList& p_warnings);
    void acknowledgeWarnings();

    void closeEvent(QCloseEvent *event);
public:
    MainWindow(QWidget *p_parent = nullptr);
    ~MainWindow();

    void purge();
    void importTeiFiles(M1Store::Item_lv2* p_folder, const QStringList& p_files);
    // virtual void mouseMoveEvent(QMouseEvent *p_event);
public slots:
    void htmlReceive(const QString& p_html);
    void setHtmlNoTabSwitch(const QString& p_html);
    void editReceive(QWidget *p_edit_widget);
    void fieldsSaved();
    void refresh();
    void refreshTrees();
    void rollback(int p_count);
    void internalLinkClicked(const QUrl& p_url);
};

}

#endif // MAINWINDOW_H
