#ifndef M1C_INTERP_AICHAT_WIDGETS_H
#define M1C_INTERP_AICHAT_WIDGETS_H

#include "m1D_edit_panel.h"

#include <QWidget>
#include <QDialog>
#include <QStringList>
#include <functional>
#include <memory>

class QStackedWidget;
class QPlainTextEdit;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QComboBox;
class QPushButton;
class QWebEngineView;
class QUrl;
class QTimer;

namespace M1Store{ class Item_lv2; }

namespace M1MidPlane{

class AIChatInterp;
class AIChatContextFolderInterp;

/**
 * @brief Modal pop-ups of the request flow of the AI chats (see AIChatInterp::onFinished())
 */
namespace AIChatDialogs{
    /// outcome of manualHandling()
    enum class ManualChoice{Imported, Retry, Discard};
    bool confirmImport(QWidget* p_parent, const QString& p_answer);
    ManualChoice manualHandling(QWidget* p_parent, const QString& p_answer, const QStringList& p_errors,
                                std::function<bool(const QString&, QStringList&)> p_import);
}

/**
 * @brief The elements of the context folder of an AI chat, each with a "Lexicon" tick-box (AICLX field of the chat, see
 * AIChatContextFolderInterp::setLexiconElement()), and a "Reload" button
 *
 * Edit widget of the context folder, also part of the pre-launch page of the AI Chat panel. Holds the folder vertex (not
 * its Interp, which is fetched when needed).
 */
class AIChatContextWidget : public QWidget{
    Q_OBJECT
public:
    explicit AIChatContextWidget(AIChatContextFolderInterp* p_folder, QWidget* p_parent = nullptr);
    void setFolder(M1Store::Item_lv2* p_folder);
    void reload();
    /// number of elements listed by the last reload()
    int count() const;
private:
    std::shared_ptr<AIChatContextFolderInterp> folderInterp() const;
    void itemChanged(QListWidgetItem* p_item);

    M1Store::Item_lv2* m_folder = nullptr;  ///< the context folder (nullptr: none)
    bool m_filling = false;                 ///< list being filled: its change signals are ignored
    QListWidget* m_list;
    QLabel* m_note;
};

/**
 * @brief Turning wheel (indeterminate wait indicator): 12 spokes of decreasing opacity rotating while the widget is visible
 */
class AIChatSpinner : public QWidget{
public:
    explicit AIChatSpinner(QWidget* p_parent = nullptr);
    QSize sizeHint() const override {return QSize(40, 40);}
protected:
    void paintEvent(QPaintEvent* p_event) override;
    void showEvent(QShowEvent* p_event) override;
    void hideEvent(QHideEvent* p_event) override;
private:
    QTimer* m_timer;
    int m_step = 0;     ///< leading spoke (0-11)
};

/**
 * @brief Non-modal pop-up shown while an answer is awaited from the API (see AIChatInterp::waitingChanged()): turning wheel,
 * progress of the request (AIChatInterp::statusChanged(): characters / tokens received so far) and a "Cancel" button
 *
 * Has no close button and ignores Escape: it disappears when the answer is complete, has failed or was cancelled.
 */
class AIChatWaitPopup : public QDialog{
    Q_OBJECT
public:
    explicit AIChatWaitPopup(QWidget* p_parent = nullptr);
    void popUp();
    void setStatus(const QString& p_status);
    /// Escape does not close the pop-up
    void reject() override {}
signals:
    /// "Cancel" clicked
    void cancelRequested();
private:
    QLabel* m_label;
};

/**
 * @brief "AI Chat" panel (edit widget of an AI chat, see AIChatInterp::get_edit_widget()); its page depends on the state of the chat
 *
 * - Pre-launch: system instructions, context elements with their Lexicon tick-boxes, warnings, model, thinking level,
 *   example cycle, first prompt (optional, sent as soon as the chat is started), "Start Chat".
 * - Ongoing: prompt + "Submit Prompt" (top) / latest cycle (bottom) in an adjustable 25/75 splitter, token usage,
 *   "Refresh Context", "Close Chat". While an answer is awaited the rest of the window is locked (busyChanged()) and
 *   only "Cancel" is available.
 * - Closed: usage totals and the latest cycle.
 *
 * UI only: the request itself (and its repair / manual handling) is run by the AIChatInterp.
 */
class AIChatPanel : public M1UI::EditPanel{
    Q_OBJECT
public:
    explicit AIChatPanel(AIChatInterp* p_interp, QWidget* p_parent = nullptr);
    virtual QString tabTitle() const {return "AI Chat";}
    virtual bool wantsFocus() const {return true;}
    void rebuild();
    /// the Interp is being destroyed: the pending draft is written, then the panel no longer uses it
    void detach(){flushDraft(); m_interp = nullptr;}
    void flushDraft();
protected:
    void hideEvent(QHideEvent* p_event) override;
private:
    QWidget* buildPreLaunchPage();
    QWidget* buildOngoingPage();
    QWidget* buildClosedPage();
    M1Store::Item_lv2* chat() const;
    void fillPreLaunch();
    void fillModelCombo();
    void saveInstructions();
    void saveField(const QString& p_value, unsigned short p_field_siid, const QString& p_what);
    void showLatestCycle(QWebEngineView* p_view);
    void loadDraft();
    QPlainTextEdit* draftArea() const;
    QTimer* m_draft_timer = nullptr;        ///< draft written to the graph 1 s after the last keystroke (see flushDraft())
    bool m_draft_pending = false;           ///< the prompt area (see draftArea()) differs from the draft field (not written yet)
    QString usageText() const;
    void setBusyUi(bool p_busy);
    void startChat();
    void submitPrompt();
    void refreshContext();
    void closeChat();
    void cycleImported();
    void countTokens();
    void internalLink(const QUrl& p_url);
    void tokensCounted(qint64 p_tokens, const QString& p_error);

    AIChatInterp* m_interp;                 ///< the chat's Interp (nullptr once detached)
    bool m_filling = false;                 ///< widgets being filled: their change signals are ignored

    QStackedWidget* m_stack;
    // pre-launch
    QPlainTextEdit* m_instructions;
    QPlainTextEdit* m_first_prompt;         ///< first prompt (same draft as m_prompt, see draftArea())
    AIChatContextWidget* m_context;
    QLabel* m_warnings;
    QComboBox* m_model;
    QComboBox* m_thinking;
    QComboBox* m_example;
    QLabel* m_token_count;
    QPushButton* m_count_pre;
    // ongoing
    QLabel* m_ongoing_title;
    QPlainTextEdit* m_prompt;
    QPushButton* m_submit;
    QPushButton* m_cancel;
    QLabel* m_status;
    QWebEngineView* m_view;
    QLabel* m_usage;
    QPushButton* m_refresh_ctx;
    QPushButton* m_close;
    QPushButton* m_count;
    AIChatWaitPopup* m_wait_popup;
    // closed
    QLabel* m_closed_label;
    QWebEngineView* m_closed_view;
};

} // namespace M1MidPlane

#endif // M1C_INTERP_AICHAT_WIDGETS_H
