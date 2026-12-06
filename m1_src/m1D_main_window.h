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


#include <QPointer>

class QProgressBar;
class QLabel;
class QPlainTextEdit;
class QHBoxLayout;

namespace M1Store{ class Item_lv2; }

namespace M1UI{

class TreeDisplay;
class FieldsPanel;
class RollbackPanel;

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
    QWidget* m_left_panel = nullptr;            ///< left side (toolbar + tree + progress footer)
    QPointer<QWidget> m_edit_widget;            ///< current "Edit" tab widget (replaced on each emitEdit)
    void editPanelBusy(bool p_busy);

    // progress of long operations (see showProgress())
    QWidget* m_progress_footer = nullptr;           ///< footer of the left panel: label + progress bar (hidden when idle)
    QLabel* m_progress_label = nullptr;
    QProgressBar* m_progress_bar = nullptr;
    QWidget* m_warnings_widget = nullptr;           ///< warnings tab (nullptr when not shown, see addWarnings())
    QPlainTextEdit* m_warnings_text = nullptr;
    void acknowledgeWarnings();
    void addTreeNavigation(QWidget* p_bar, QHBoxLayout* p_bar_layout, M1UI::TreeDisplay* p_tree);

    void closeEvent(QCloseEvent *event);
public:
    MainWindow(QWidget *p_parent = nullptr);
    ~MainWindow();

    void purge();
    void releaseEditWidget();
    void showProgress(const QString& p_label, double p_fraction);
    void hideProgress();
    void addWarnings(const QString& p_tab_title, const QStringList& p_warnings);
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
