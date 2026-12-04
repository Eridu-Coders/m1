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
 * @brief "AI Chat" panel (edit widget of an AI chat, see AIChatInterp::get_edit_widget()); its page depends on the state of the chat
 *
 * - Pre-launch: system instructions, context elements with their Lexicon tick-boxes, warnings, model, thinking level,
 *   example cycle, "Start Chat".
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
    /// the Interp is being destroyed: the panel no longer uses it
    void detach(){m_interp = nullptr;}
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
    QString usageText() const;
    void setBusyUi(bool p_busy);
    void startChat();
    void submitPrompt();
    void refreshContext();
    void closeChat();
    void cycleImported();

    AIChatInterp* m_interp;                 ///< the chat's Interp (nullptr once detached)
    bool m_filling = false;                 ///< widgets being filled: their change signals are ignored

    QStackedWidget* m_stack;
    // pre-launch
    QPlainTextEdit* m_instructions;
    AIChatContextWidget* m_context;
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

/**
 * @brief Manual relay of one conversation cycle of an ongoing AI chat, through the clipboard (build/test phase only:
 * stands in for the Gemini backend; chosen with the "Manual relay" pseudo-model)
 *
 * The user types the question, copies the request (AIChatInterp::relayRequest()) and pastes it into a new chatbot
 * conversation, then pastes the reply back and imports it (AIChatInterp::importCycle()). Invalid answer: the first time,
 * a repair request (AIChatInterp::repairRequest()) is put on the clipboard; after that, the answer is corrected by hand
 * and its import must be confirmed.
 */
class AIChatRelayDialog : public QDialog{
    Q_OBJECT
public:
    AIChatRelayDialog(AIChatInterp* p_interp, QWidget* p_parent = nullptr, const QString& p_question = QString());
    /// the cycle created by the import (nullptr until an answer has been imported)
    M1Store::Item_lv2* newCycle() const{return m_new_cycle;}
private:
    void copyRequest();
    void importAnswer();
    void setStatus(const QString& p_text, const bool p_error = false);

    AIChatInterp* m_interp;                         ///< the chat's Interp
    M1Store::Item_lv2* m_new_cycle = nullptr;       ///< the imported cycle
    int m_failures = 0;                             ///< failed imports of this cycle (0: none, 1: repair requested, 2+: manual correction)
    QString m_sent_question;                        ///< the question of the copied request (frozen once copied)
    QPlainTextEdit* m_question;                     ///< question (plain text)
    QPlainTextEdit* m_answer;                       ///< reply as pasted
    QLabel* m_status;                               ///< instructions / outcome
    QPlainTextEdit* m_errors;                       ///< problems found in the last answer
    QPushButton* m_import_button;                   ///< "Import Answer"
};

} // namespace M1MidPlane

#endif // M1C_INTERP_AICHAT_WIDGETS_H
