#ifndef M1D_AICHAT_PANEL_H
#define M1D_AICHAT_PANEL_H

#include <QWidget>
#include <QStringList>
#include <QList>
#include <QPair>
#include "m1B_gemini.h"

class QStackedWidget;
class QPlainTextEdit;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QComboBox;
class QPushButton;
class QWebEngineView;

namespace M1Store{ class Item_lv2; }

namespace M1UI{

/**
 * @brief "AI Chat" tab: shown when an AI chat is selected in the left tree; its page depends on the state of the chat
 *
 * - Pre-launch: system instructions, context elements with their Lexicon tick-boxes, warnings, model, thinking level,
 *   example cycle, "Start Chat".
 * - Ongoing: prompt + "Submit Prompt" (top) / latest cycle (bottom) in an adjustable 25/75 splitter, token usage,
 *   "Refresh Context", "Close Chat". While an answer is awaited the rest of the window is disabled (busyChanged()) and
 *   only "Cancel" is available.
 * - Closed: usage totals and the latest cycle.
 *
 * Invalid answer: one automatic repair request, then manual handling (edit / retry / discard). After a manual retry,
 * the answer must be accepted before it is imported.
 */
class AIChatPanel : public QWidget{
    Q_OBJECT
public:
    explicit AIChatPanel(QWidget* p_parent = nullptr);
    void setChat(M1Store::Item_lv2* p_chat);
    M1Store::Item_lv2* chat() const{return m_chat;}
    bool isBusy() const{return m_busy;}
signals:
    /// a request started (true) or ended (false)
    void busyChanged(bool p_busy);
    /// the graph has changed (state, new cycle, ...): the trees must be refreshed
    void graphChanged();
private slots:
    void startChat();
    void submitPrompt();
    void refreshContext();
    void closeChat();
    void contextItemChanged(QListWidgetItem* p_item);
    void onModelsListed(const QStringList& p_models);
    void onProgress(int p_chars, qint64 p_tokens);
    void onFinished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage);
    void onFailed(const QString& p_error);
private:
    QWidget* buildPreLaunchPage();
    QWidget* buildOngoingPage();
    QWidget* buildClosedPage();
    void rebuild();
    void fillPreLaunch();
    void fillModelCombo();
    void saveInstructions();
    void saveField(const QString& p_value, unsigned short p_field_siid, const QString& p_what);
    void showLatestCycle(QWebEngineView* p_view);
    QString usageText() const;
    void send(const QList<QPair<QString, QString>>& p_turns);
    void setBusy(bool p_busy);
    bool tryImport(const QString& p_answer, QStringList& p_errors);
    void manualHandling(const QString& p_answer, const QStringList& p_errors);

    M1Store::Item_lv2* m_chat = nullptr;
    M1Store::GeminiBackend* m_backend;
    QStringList m_models;                       ///< models listed by the API (empty until listed, or if listing failed)
    bool m_busy = false;
    bool m_filling = false;                     ///< widgets being filled: their change signals are ignored

    // current request
    QString m_question;                         ///< question of the cycle in progress
    bool m_repair_sent = false;                 ///< the automatic repair request has been sent for this question
    bool m_manual_retry = false;                ///< the question was resent by hand --> the answer must be accepted
    M1Store::GeminiBackend::Usage m_last_usage; ///< usage of the last request

    QStackedWidget* m_stack;
    // pre-launch
    QPlainTextEdit* m_instructions;
    QListWidget* m_context_list;
    QLabel* m_warnings;
    QComboBox* m_model;
    QComboBox* m_thinking;
    QComboBox* m_example;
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
    // closed
    QLabel* m_closed_label;
    QWebEngineView* m_closed_view;
};

} // namespace M1UI

#endif // M1D_AICHAT_PANEL_H
