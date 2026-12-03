#ifndef M1D_AICHAT_RELAY_H
#define M1D_AICHAT_RELAY_H

#include <QDialog>

class QPlainTextEdit;
class QLabel;
class QPushButton;

namespace M1Store{ class Item_lv2; }

namespace M1UI{

/**
 * @brief Manual relay of one conversation cycle of an ongoing AI chat, through the clipboard (build/test phase only:
 * stands in for the Gemini backend until the Chat tab exists)
 *
 * The user types the question, copies the request (AIChat::relayRequest()) and pastes it into a new chatbot
 * conversation, then pastes the reply back and imports it (AIChat::appendCycle()). Invalid answer: the first time,
 * a repair request (AIChat::repairRequest()) is put on the clipboard; after that, the answer is corrected by hand and
 * its import must be confirmed.
 */
class AIChatRelayDialog : public QDialog{
    Q_OBJECT
public:
    AIChatRelayDialog(M1Store::Item_lv2* p_chat, QWidget* p_parent = nullptr, const QString& p_question = QString());
    /// the cycle created by the import (nullptr until an answer has been imported)
    M1Store::Item_lv2* newCycle() const{return m_new_cycle;}
private slots:
    void copyRequest();
    void importAnswer();
private:
    void setStatus(const QString& p_text, const bool p_error = false);

    M1Store::Item_lv2* m_chat;                      ///< the chat
    M1Store::Item_lv2* m_new_cycle = nullptr;       ///< the imported cycle
    int m_failures = 0;                             ///< failed imports of this cycle (0: none, 1: repair requested, 2+: manual correction)
    QString m_sent_question;                        ///< the question of the copied request (frozen once copied)
    QPlainTextEdit* m_question;                     ///< question (plain text)
    QPlainTextEdit* m_answer;                       ///< reply as pasted
    QLabel* m_status;                               ///< instructions / outcome
    QPlainTextEdit* m_errors;                       ///< problems found in the last answer
    QPushButton* m_import_button;                   ///< "Import Answer"
};

} // namespace M1UI

#endif // M1D_AICHAT_RELAY_H
