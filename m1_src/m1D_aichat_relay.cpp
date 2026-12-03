#include "m1D_aichat_relay.h"
#include "m1B_aichat.h"
#include "m1B_archive.h"
#include "m1B_lv2_item.h"
#include "m1A_env.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QLabel>
#include <QPushButton>
#include <QClipboard>
#include <QGuiApplication>
#include <QMessageBox>

/**
 * @brief Builds the dialog for an ongoing chat
 * @param p_chat the chat (must be ongoing)
 * @param p_parent parent widget
 * @param p_question initial question (e.g. typed in the AI Chat tab)
 */
M1UI::AIChatRelayDialog::AIChatRelayDialog(M1Store::Item_lv2* p_chat, QWidget* p_parent, const QString& p_question) : QDialog(p_parent), m_chat(p_chat){
    setWindowTitle(QString("Manual relay: %1").arg(p_chat->text()));
    resize(900, 800);
    QVBoxLayout* l_layout = new QVBoxLayout(this);

    l_layout->addWidget(new QLabel("1. Question (plain text, blank lines separate paragraphs):", this));
    m_question = new QPlainTextEdit(this);
    m_question->setPlainText(p_question);
    l_layout->addWidget(m_question, 2);
    QPushButton* l_copy_button = new QPushButton("Copy Request to Clipboard", this);
    l_layout->addWidget(l_copy_button, 0, Qt::AlignLeft);

    l_layout->addWidget(new QLabel("2. Paste the request into a NEW chatbot conversation, then paste its reply here:", this));
    m_answer = new QPlainTextEdit(this);
    m_answer->setLineWrapMode(QPlainTextEdit::NoWrap);
    l_layout->addWidget(m_answer, 4);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    l_layout->addWidget(m_status);
    m_errors = new QPlainTextEdit(this);
    m_errors->setReadOnly(true);
    m_errors->setStyleSheet("color: #b00;");
    m_errors->hide();
    l_layout->addWidget(m_errors, 1);

    QHBoxLayout* l_buttons = new QHBoxLayout();
    m_import_button = new QPushButton("Import Answer", this);
    m_import_button->setEnabled(false);
    QPushButton* l_cancel_button = new QPushButton("Cancel", this);
    l_buttons->addStretch();
    l_buttons->addWidget(m_import_button);
    l_buttons->addWidget(l_cancel_button);
    l_layout->addLayout(l_buttons);

    connect(l_copy_button, &QPushButton::clicked, this, &AIChatRelayDialog::copyRequest);
    connect(m_import_button, &QPushButton::clicked, this, &AIChatRelayDialog::importAnswer);
    connect(l_cancel_button, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_answer, &QPlainTextEdit::textChanged, this, [this](){
        m_import_button->setEnabled(!m_sent_question.isEmpty() && m_answer->toPlainText().trimmed().length() > 0);
    });
}

/**
 * @brief Shows a status message
 * @param p_text the message
 * @param p_error true to show it as an error
 */
void M1UI::AIChatRelayDialog::setStatus(const QString& p_text, const bool p_error){
    m_status->setStyleSheet(p_error ? "color: #b00; font-weight: bold;" : "");
    m_status->setText(p_text);
}

/**
 * @brief "Copy Request to Clipboard": builds the request for the current question, puts it on the clipboard and
 * freezes the question (the imported cycle must hold the question actually sent)
 */
void M1UI::AIChatRelayDialog::copyRequest(){
    const QString l_question = m_question->toPlainText().trimmed();
    if(l_question.isEmpty()){
        setStatus("Type a question first.", true);
        return;
    }
    const QString l_request = M1Store::AIChat::relayRequest(m_chat, l_question);
    QGuiApplication::clipboard()->setText(l_request);
    m_sent_question = l_question;
    m_question->setReadOnly(true);
    m_failures = 0;
    m_errors->hide();
    m_import_button->setEnabled(m_answer->toPlainText().trimmed().length() > 0);
    setStatus(QString("Request copied to the clipboard (%1 characters). Paste it into a new chatbot conversation, "
                      "then paste the reply above and click \"Import Answer\".").arg(l_request.length()));
}

/**
 * @brief "Import Answer": extracts the <div type="answer"> from the pasted reply and imports the cycle. On failure:
 * repair request on the clipboard the first time, manual correction afterwards (confirmed before import)
 */
void M1UI::AIChatRelayDialog::importAnswer(){
    const QString l_answer = M1Store::AIChat::extractAnswer(m_answer->toPlainText());
    // after a failed repair, the answer is corrected by hand: its import is confirmed first
    if(m_failures >= 2 &&
       QMessageBox::question(this, "Import Answer", "This answer has been corrected by hand. Import it into the chat log?") != QMessageBox::Yes)
        return;

    QStringList l_errors;
    M1Store::Item_lv2* l_cycle = M1Store::AIChat::importCycle(m_chat, m_sent_question, l_answer, l_errors);
    if(l_cycle == nullptr){
        m_failures++;
        m_errors->setPlainText(l_errors.join("\n"));
        m_errors->show();
        if(m_failures == 1){
            QGuiApplication::clipboard()->setText(M1Store::AIChat::repairRequest(l_answer, l_errors));
            setStatus("Invalid answer (see below). A repair request has been copied to the clipboard: paste it into the SAME "
                      "chatbot conversation, then replace the reply above with the corrected one and import again.", true);
        }
        else
            setStatus("The answer is still invalid (see below). Correct it by hand above, or paste another reply, then import again.", true);
        return;
    }
    m_new_cycle = l_cycle;
    accept();
}
