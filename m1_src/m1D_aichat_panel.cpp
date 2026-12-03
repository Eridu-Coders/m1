#include "m1D_aichat_panel.h"
#include "m1D_aichat_relay.h"
#include "m1B_aichat.h"
#include "m1B_archive.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"
#include "m1B_graph_init.h"
#include "m1C_interp.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QStackedWidget>
#include <QSplitter>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QMessageBox>
#include <QDialog>
#include <QWebEngineView>
#include <QSettings>

/**
 * @brief Builds the three pages and asks the API for the model list
 * @param p_parent parent widget
 */
M1UI::AIChatPanel::AIChatPanel(QWidget* p_parent) : QWidget(p_parent){
    m_backend = new M1Store::GeminiBackend(this);
    connect(m_backend, &M1Store::GeminiBackend::modelsListed, this, &AIChatPanel::onModelsListed);
    connect(m_backend, &M1Store::GeminiBackend::progress, this, &AIChatPanel::onProgress);
    connect(m_backend, &M1Store::GeminiBackend::finished, this, &AIChatPanel::onFinished);
    connect(m_backend, &M1Store::GeminiBackend::failed, this, &AIChatPanel::onFailed);

    QVBoxLayout* l_layout = new QVBoxLayout(this);
    l_layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget(this);
    l_layout->addWidget(m_stack);
    m_stack->addWidget(buildPreLaunchPage());
    m_stack->addWidget(buildOngoingPage());
    m_stack->addWidget(buildClosedPage());

    m_backend->listModels();
}

/// pre-launch page
QWidget* M1UI::AIChatPanel::buildPreLaunchPage(){
    QWidget* l_page = new QWidget(this);
    QVBoxLayout* l_layout = new QVBoxLayout(l_page);

    QHBoxLayout* l_instr_head = new QHBoxLayout();
    l_instr_head->addWidget(new QLabel("<b>System instructions</b> (the output format rules, example and context are added to them)", l_page), 1);
    QPushButton* l_reset = new QPushButton("Reset to Default", l_page);
    l_instr_head->addWidget(l_reset);
    l_layout->addLayout(l_instr_head);
    m_instructions = new QPlainTextEdit(l_page);
    l_layout->addWidget(m_instructions, 3);

    QHBoxLayout* l_ctx_head = new QHBoxLayout();
    l_ctx_head->addWidget(new QLabel("<b>Context</b> (items of the context folder; ticked: their lexicon entries are included)", l_page), 1);
    QPushButton* l_reload = new QPushButton("Reload", l_page);
    l_ctx_head->addWidget(l_reload);
    l_layout->addLayout(l_ctx_head);
    m_context_list = new QListWidget(l_page);
    l_layout->addWidget(m_context_list, 2);

    m_warnings = new QLabel(l_page);
    m_warnings->setWordWrap(true);
    m_warnings->setStyleSheet("color: #b60;");
    l_layout->addWidget(m_warnings);

    QFormLayout* l_form = new QFormLayout();
    m_model = new QComboBox(l_page);
    m_thinking = new QComboBox(l_page);
    m_thinking->addItems(M1Store::GeminiBackend::thinkingLevels());
    m_example = new QComboBox(l_page);
    l_form->addRow("Model:", m_model);
    l_form->addRow("Thinking level:", m_thinking);
    l_form->addRow("Example cycle:", m_example);
    l_layout->addLayout(l_form);

    QPushButton* l_start = new QPushButton("Start Chat", l_page);
    l_layout->addWidget(l_start, 0, Qt::AlignRight);

    connect(l_reset, &QPushButton::clicked, this, [this](){m_instructions->setPlainText(M1Store::AIChat::defaultInstructions());});
    connect(l_reload, &QPushButton::clicked, this, [this](){fillPreLaunch();});
    connect(m_context_list, &QListWidget::itemChanged, this, &AIChatPanel::contextItemChanged);
    connect(m_model, &QComboBox::activated, this, [this](){
        saveField(m_model->currentText(), M1Env::AICHAT_MODEL_SIID, "model");
        fillPreLaunch();    // warnings depend on the model (API key)
    });
    connect(m_thinking, &QComboBox::activated, this, [this](){saveField(m_thinking->currentText(), M1Env::AICHAT_THINKING_SIID, "thinking level");});
    connect(m_example, &QComboBox::activated, this, [this](){saveField(m_example->currentData().toString(), M1Env::AICHAT_EXAMPLE_SIID, "example cycle");});
    connect(l_start, &QPushButton::clicked, this, &AIChatPanel::startChat);
    return l_page;
}

/// ongoing page
QWidget* M1UI::AIChatPanel::buildOngoingPage(){
    QWidget* l_page = new QWidget(this);
    QVBoxLayout* l_layout = new QVBoxLayout(l_page);
    m_ongoing_title = new QLabel(l_page);
    l_layout->addWidget(m_ongoing_title);

    QSplitter* l_splitter = new QSplitter(Qt::Vertical, l_page);
    QWidget* l_top = new QWidget(l_splitter);
    QVBoxLayout* l_top_layout = new QVBoxLayout(l_top);
    l_top_layout->setContentsMargins(0, 0, 0, 0);
    m_prompt = new QPlainTextEdit(l_top);
    m_prompt->setPlaceholderText("Question (plain text, blank lines separate paragraphs)");
    l_top_layout->addWidget(m_prompt, 1);
    QHBoxLayout* l_buttons = new QHBoxLayout();
    m_status = new QLabel(l_top);
    m_status->setWordWrap(true);
    l_buttons->addWidget(m_status, 1);
    m_cancel = new QPushButton("Cancel", l_top);
    m_cancel->hide();
    m_submit = new QPushButton("Submit Prompt", l_top);
    l_buttons->addWidget(m_cancel);
    l_buttons->addWidget(m_submit);
    l_top_layout->addLayout(l_buttons);
    m_view = new QWebEngineView(l_splitter);
    l_splitter->addWidget(l_top);
    l_splitter->addWidget(m_view);
    l_splitter->setStretchFactor(0, 1);
    l_splitter->setStretchFactor(1, 3);
    l_splitter->setSizes({250, 750});
    l_layout->addWidget(l_splitter, 1);

    QHBoxLayout* l_footer = new QHBoxLayout();
    m_usage = new QLabel(l_page);
    m_usage->setWordWrap(true);
    l_footer->addWidget(m_usage, 1);
    m_refresh_ctx = new QPushButton("Refresh Context", l_page);
    m_close = new QPushButton("Close Chat", l_page);
    l_footer->addWidget(m_refresh_ctx);
    l_footer->addWidget(m_close);
    l_layout->addLayout(l_footer);

    connect(m_submit, &QPushButton::clicked, this, &AIChatPanel::submitPrompt);
    connect(m_cancel, &QPushButton::clicked, m_backend, &M1Store::GeminiBackend::cancel);
    connect(m_refresh_ctx, &QPushButton::clicked, this, &AIChatPanel::refreshContext);
    connect(m_close, &QPushButton::clicked, this, &AIChatPanel::closeChat);
    return l_page;
}

/// closed page
QWidget* M1UI::AIChatPanel::buildClosedPage(){
    QWidget* l_page = new QWidget(this);
    QVBoxLayout* l_layout = new QVBoxLayout(l_page);
    m_closed_label = new QLabel(l_page);
    m_closed_label->setWordWrap(true);
    l_layout->addWidget(m_closed_label);
    m_closed_view = new QWebEngineView(l_page);
    l_layout->addWidget(m_closed_view, 1);
    return l_page;
}

/**
 * @brief Shows a chat (ignored while a request is in progress). Unsaved instructions of the previous pre-launch chat are saved
 * @param p_chat the chat (nullptr: none)
 */
void M1UI::AIChatPanel::setChat(M1Store::Item_lv2* p_chat){
    if(m_busy) return;
    if(m_chat != nullptr && p_chat != m_chat) saveInstructions();
    m_chat = M1Store::AIChat::isChat(p_chat) ? p_chat : nullptr;
    rebuild();
}

/// fills the page of the current state of the chat
void M1UI::AIChatPanel::rebuild(){
    const M1Store::AIChat::State l_state = M1Store::AIChat::state(m_chat);
    if(l_state == M1Store::AIChat::State::PreLaunch){
        m_stack->setCurrentIndex(0);
        m_filling = true;
        m_instructions->setPlainText(m_chat->getField(M1Env::AICHAT_INSTRUCTIONS_SIID));
        m_filling = false;
        fillPreLaunch();
    }
    else if(l_state == M1Store::AIChat::State::Ongoing){
        m_stack->setCurrentIndex(1);
        m_ongoing_title->setText(QString("<b>%1</b> &mdash; %2, thinking %3")
                                     .arg(QString(m_chat->text()).toHtmlEscaped(), m_chat->getField(M1Env::AICHAT_MODEL_SIID),
                                          m_chat->getField(M1Env::AICHAT_THINKING_SIID)));
        m_status->clear();
        m_usage->setText(usageText());
        showLatestCycle(m_view);
    }
    else if(l_state == M1Store::AIChat::State::Closed){
        m_stack->setCurrentIndex(2);
        m_closed_label->setText(QString("<b>%1</b> (closed)<br>%2").arg(QString(m_chat->text()).toHtmlEscaped(), usageText()));
        showLatestCycle(m_closed_view);
    }
}

/// pre-launch page: context list, combos, warnings (the instructions are left as they are)
void M1UI::AIChatPanel::fillPreLaunch(){
    if(m_chat == nullptr) return;
    m_filling = true;
    QStringList l_warnings;

    m_context_list->clear();
    const QSet<unsigned long long> l_lexicon = M1Store::AIChat::lexiconElements(m_chat);
    const QList<M1Store::Item_lv2*> l_elements = M1Store::AIChat::contextElements(m_chat);
    for(M1Store::Item_lv2* l_element : l_elements){
        QListWidgetItem* l_item = new QListWidgetItem(QString("%1  (Lexicon)").arg(l_element->text()), m_context_list);
        l_item->setFlags(l_item->flags() | Qt::ItemIsUserCheckable);
        l_item->setCheckState(l_lexicon.contains(l_element->item_id()) ? Qt::Checked : Qt::Unchecked);
        l_item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(l_element->item_id()));
    }
    if(l_elements.isEmpty()) l_warnings.append("The context folder is empty: the chat will have no context documents.");

    fillModelCombo();
    m_thinking->setCurrentText(m_chat->getField(M1Env::AICHAT_THINKING_SIID));

    m_example->clear();
    m_example->addItem("(none)", QString());
    const QString l_current_example = m_chat->getField(M1Env::AICHAT_EXAMPLE_SIID);
    for(M1Store::Item_lv2* l_cycle : M1Store::AIChat::exampleCycles()){
        // label: the chat (or text) the cycle belongs to + its number
        QString l_owner;
        for(M1Store::Item_lv2_iterator l_it = l_cycle->getIteratorTop(); !l_it.beyondEnd() && l_owner.isEmpty(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID))
                l_owner = l_it.at()->getTarget_lv2()->text();
        m_example->addItem(QString("%1, cycle %2").arg(l_owner, l_cycle->getField(M1Env::TEI_N_ATTR_SIID)), QString::number(l_cycle->item_id()));
    }
    const int l_ex_index = m_example->findData(l_current_example);
    m_example->setCurrentIndex(l_ex_index >= 0 ? l_ex_index : 0);
    if(m_example->count() == 1) l_warnings.append("No example cycle: select one with \"Select as Example Cycle\" on a <div type=\"cycle\">.");

    if(m_model->currentText() != M1Store::GeminiBackend::MANUAL_RELAY_MODEL && M1Store::GeminiBackend::apiKey().isEmpty())
        l_warnings.append(QString("No Gemini API key: set gemini/api_key in %1.").arg(M1Store::GeminiBackend::settings().fileName()));
    m_warnings->setText(l_warnings.join("<br>"));
    m_filling = false;
}

/// model combo: models listed by the API, the model of the chat, the default model, and the manual relay
void M1UI::AIChatPanel::fillModelCombo(){
    const QString l_current = m_chat != nullptr ? m_chat->getField(M1Env::AICHAT_MODEL_SIID) : QString();
    QStringList l_models = m_models;
    const QString l_default = M1Store::GeminiBackend::settings().value("gemini/default_model").toString();
    if(l_default.length() > 0 && !l_models.contains(l_default)) l_models.prepend(l_default);
    if(l_current.length() > 0 && l_current != M1Store::GeminiBackend::MANUAL_RELAY_MODEL && !l_models.contains(l_current))
        l_models.prepend(l_current);
    l_models.append(M1Store::GeminiBackend::MANUAL_RELAY_MODEL);
    m_model->clear();
    m_model->addItems(l_models);
    m_model->setCurrentText(l_current.length() > 0 ? l_current : l_default);
}

/// [slot] model list from the API
void M1UI::AIChatPanel::onModelsListed(const QStringList& p_models){
    m_models = p_models;
    std::sort(m_models.begin(), m_models.end());
    if(M1Store::AIChat::state(m_chat) == M1Store::AIChat::State::PreLaunch){
        m_filling = true;
        fillModelCombo();
        m_filling = false;
    }
}

/**
 * @brief Saves a field of the chat in its own Transaction (nothing if unchanged)
 * @param p_value the new value
 * @param p_field_siid the field type
 * @param p_what what it is (transaction label)
 */
void M1UI::AIChatPanel::saveField(const QString& p_value, unsigned short p_field_siid, const QString& p_what){
    if(m_filling || m_chat == nullptr || m_chat->getField(p_field_siid) == p_value) return;
    M1Store::Transaction l_archive_tx(QString("AI chat %1: %2").arg(p_what, m_chat->text()));
    m_chat->setFieldEdge(p_value, p_field_siid);
}

/// saves the instructions of a pre-launch chat if they were changed
void M1UI::AIChatPanel::saveInstructions(){
    if(M1Store::AIChat::state(m_chat) != M1Store::AIChat::State::PreLaunch) return;
    saveField(m_instructions->toPlainText(), M1Env::AICHAT_INSTRUCTIONS_SIID, "instructions");
}

/// [slot] Lexicon tick-box of a context element
void M1UI::AIChatPanel::contextItemChanged(QListWidgetItem* p_item){
    if(m_filling || m_chat == nullptr) return;
    M1Store::Item_lv2* l_element = M1Store::Item_lv2::getExisting(M1Env::ItemID(p_item->data(Qt::UserRole).toULongLong()));
    M1Store::Transaction l_archive_tx(QString("AI chat lexicon: %1").arg(m_chat->text()));
    M1Store::AIChat::setLexiconElement(m_chat, l_element, p_item->checkState() == Qt::Checked);
}

/// [slot] "Start Chat": settings saved, pre-launch --> ongoing (context snapshot taken)
void M1UI::AIChatPanel::startChat(){
    if(m_chat == nullptr) return;
    saveInstructions();
    {
        M1Store::Transaction l_archive_tx(QString("Start AI chat %1").arg(m_chat->text()));
        M1Store::AIChat::startChat(m_chat);
    }
    rebuild();
    emit graphChanged();
}

/// usage totals of the chat (+ last request)
QString M1UI::AIChatPanel::usageText() const{
    if(m_chat == nullptr) return QString();
    QString l_ret = QString("Totals: prompt %1 tokens (%2 cached), output %3 tokens, about $%4")
                        .arg(m_chat->getField(M1Env::AICHAT_PROMPT_TOKENS_SIID).toLongLong())
                        .arg(m_chat->getField(M1Env::AICHAT_CACHED_TOKENS_SIID).toLongLong())
                        .arg(m_chat->getField(M1Env::AICHAT_OUTPUT_TOKENS_SIID).toLongLong())
                        .arg(m_chat->getField(M1Env::AICHAT_COST_SIID).toDouble(), 0, 'f', 3);
    if(m_last_usage.m_prompt > 0)
        l_ret = QString("Last request: prompt %1 tokens (%2 cached), output %3 + %4 thinking tokens.<br>")
                    .arg(m_last_usage.m_prompt).arg(m_last_usage.m_cached).arg(m_last_usage.m_output).arg(m_last_usage.m_thoughts) + l_ret;
    return l_ret;
}

/// shows the latest cycle of the chat log in a view
void M1UI::AIChatPanel::showLatestCycle(QWebEngineView* p_view){
    const QList<M1Store::Item_lv2*> l_cycles = M1Store::AIChat::cycles(M1Store::AIChat::chatLog(m_chat));
    if(l_cycles.isEmpty()) p_view->setHtml("<p><i>No cycle yet.</i></p>");
    else p_view->setHtml(M1MidPlane::Interp::pageHtml(l_cycles.last()));
}

/**
 * @brief Busy state: prompt and buttons, Cancel, rest of the window (busyChanged())
 * @param p_busy true while a request is in progress
 */
void M1UI::AIChatPanel::setBusy(bool p_busy){
    m_busy = p_busy;
    m_prompt->setReadOnly(p_busy);
    m_submit->setEnabled(!p_busy);
    m_refresh_ctx->setEnabled(!p_busy);
    m_close->setEnabled(!p_busy);
    m_cancel->setVisible(p_busy);
    emit busyChanged(p_busy);
}

/// [slot] "Submit Prompt": manual relay dialog, or Gemini request
void M1UI::AIChatPanel::submitPrompt(){
    const QString l_question = m_prompt->toPlainText().trimmed();
    if(m_chat == nullptr || l_question.isEmpty()) return;
    if(m_chat->getField(M1Env::AICHAT_MODEL_SIID) == M1Store::GeminiBackend::MANUAL_RELAY_MODEL){
        AIChatRelayDialog l_dialog(m_chat, this, l_question);
        if(l_dialog.exec() == QDialog::Accepted && l_dialog.newCycle() != nullptr){
            m_prompt->clear();
            m_status->setText("Answer imported.");
            showLatestCycle(m_view);
            emit graphChanged();
        }
        return;
    }
    m_question = l_question;
    m_repair_sent = false;
    m_manual_retry = false;
    send(M1Store::AIChat::requestTurns(m_chat, m_question));
}

/**
 * @brief Sends a request (system part from the chat, given turns)
 * @param p_turns the conversation turns
 */
void M1UI::AIChatPanel::send(const QList<QPair<QString, QString>>& p_turns){
    setBusy(true);
    m_status->setText(m_repair_sent ? "Invalid answer: repair request sent, waiting..." : "Request sent, waiting...");
    m_backend->generate(m_chat->getField(M1Env::AICHAT_MODEL_SIID), m_chat->getField(M1Env::AICHAT_THINKING_SIID),
                        M1Store::AIChat::systemPrompt(m_chat), p_turns);
}

/// [slot] answer streaming in
void M1UI::AIChatPanel::onProgress(int p_chars, qint64 p_tokens){
    m_status->setText(QString("Receiving: %1 characters, %2 tokens (thinking included)").arg(p_chars).arg(p_tokens));
}

/**
 * @brief Imports an answer for the current question
 * @param p_answer the answer
 * @param p_errors receives the problems found
 * @return true if the cycle was imported
 */
bool M1UI::AIChatPanel::tryImport(const QString& p_answer, QStringList& p_errors){
    M1Store::Item_lv2* l_cycle = M1Store::AIChat::importCycle(m_chat, m_question, p_answer, p_errors);
    if(l_cycle == nullptr) return false;
    m_prompt->clear();
    m_status->setText("Answer imported.");
    m_usage->setText(usageText());
    showLatestCycle(m_view);
    emit graphChanged();
    return true;
}

/// [slot] complete answer: usage recorded, then import (automatic repair the first time it fails, then manual handling)
void M1UI::AIChatPanel::onFinished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage){
    m_last_usage = p_usage;
    {
        M1Store::Transaction l_archive_tx(QString("AI chat usage: %1").arg(m_chat->text()));
        M1Store::AIChat::addUsage(m_chat, p_usage.m_prompt, p_usage.m_cached, p_usage.m_output + p_usage.m_thoughts,
                                  M1Store::GeminiBackend::cost(p_usage));
    }
    m_usage->setText(usageText());

    const QString l_answer = M1Store::AIChat::extractAnswer(p_text);
    if(m_manual_retry){
        QMessageBox l_box(QMessageBox::Question, "AI Chat", "Answer to the resent question received. Import it into the chat log?",
                          QMessageBox::Yes | QMessageBox::No, this);
        l_box.setDetailedText(l_answer);
        if(l_box.exec() != QMessageBox::Yes){
            setBusy(false);
            m_status->setText("Answer discarded.");
            return;
        }
    }
    QStringList l_errors;
    if(tryImport(l_answer, l_errors)){
        setBusy(false);
        return;
    }
    if(!m_repair_sent){
        m_repair_sent = true;
        QList<QPair<QString, QString>> l_turns = M1Store::AIChat::requestTurns(m_chat, m_question);
        l_turns.append({"model", p_text});
        l_turns.append({"user", M1Store::AIChat::repairRequest(l_answer, l_errors)});
        send(l_turns);
        return;
    }
    setBusy(false);
    manualHandling(l_answer, l_errors);
}

/// [slot] request failed or cancelled
void M1UI::AIChatPanel::onFailed(const QString& p_error){
    setBusy(false);
    m_status->setText(QString("Request failed: %1").arg(p_error));
    if(p_error != "cancelled") QMessageBox::warning(this, "AI Chat", QString("The request failed:\n%1").arg(p_error));
}

/**
 * @brief Invalid answer after the automatic repair: pop-up with the problems and the raw answer, which can be corrected
 * and imported (after confirmation), or the question resent, or the answer discarded
 * @param p_answer the answer
 * @param p_errors the problems found
 */
void M1UI::AIChatPanel::manualHandling(const QString& p_answer, const QStringList& p_errors){
    QDialog l_dialog(this);
    l_dialog.setWindowTitle("AI Chat: invalid answer");
    l_dialog.resize(900, 700);
    QVBoxLayout* l_layout = new QVBoxLayout(&l_dialog);
    l_layout->addWidget(new QLabel("The answer could not be imported, even after a repair request:", &l_dialog));
    QPlainTextEdit* l_errors = new QPlainTextEdit(p_errors.join("\n"), &l_dialog);
    l_errors->setReadOnly(true);
    l_errors->setStyleSheet("color: #b00;");
    l_layout->addWidget(l_errors, 1);
    l_layout->addWidget(new QLabel("Raw answer (can be corrected here):", &l_dialog));
    QPlainTextEdit* l_answer = new QPlainTextEdit(p_answer, &l_dialog);
    l_answer->setLineWrapMode(QPlainTextEdit::NoWrap);
    l_layout->addWidget(l_answer, 3);
    QHBoxLayout* l_buttons = new QHBoxLayout();
    QPushButton* l_import = new QPushButton("Import Corrected Answer", &l_dialog);
    QPushButton* l_retry = new QPushButton("Resend Question", &l_dialog);
    QPushButton* l_discard = new QPushButton("Discard", &l_dialog);
    l_buttons->addStretch();
    l_buttons->addWidget(l_import);
    l_buttons->addWidget(l_retry);
    l_buttons->addWidget(l_discard);
    l_layout->addLayout(l_buttons);

    bool l_retry_requested = false;
    connect(l_discard, &QPushButton::clicked, &l_dialog, &QDialog::reject);
    connect(l_retry, &QPushButton::clicked, &l_dialog, [&](){l_retry_requested = true; l_dialog.reject();});
    connect(l_import, &QPushButton::clicked, &l_dialog, [&](){
        if(QMessageBox::question(&l_dialog, "AI Chat", "Import this corrected answer into the chat log?") != QMessageBox::Yes) return;
        QStringList l_new_errors;
        if(tryImport(M1Store::AIChat::extractAnswer(l_answer->toPlainText()), l_new_errors)) l_dialog.accept();
        else l_errors->setPlainText(l_new_errors.join("\n"));
    });
    if(l_dialog.exec() == QDialog::Accepted) return;
    if(l_retry_requested){
        m_repair_sent = false;
        m_manual_retry = true;
        send(M1Store::AIChat::requestTurns(m_chat, m_question));
    }
    else m_status->setText("Answer discarded.");
}

/// [slot] "Refresh Context": new snapshot of the context folder
void M1UI::AIChatPanel::refreshContext(){
    if(m_chat == nullptr) return;
    QStringList l_warnings;
    int l_size = 0;
    {
        M1Store::Transaction l_archive_tx(QString("Refresh context of AI chat %1").arg(m_chat->text()));
        l_size = M1Store::AIChat::refreshContext(m_chat, l_warnings);
    }
    QMessageBox::information(this, "Refresh Context", QString("Context snapshot: %1 characters (about %2 tokens).%3")
                                                          .arg(l_size).arg(l_size / 4)
                                                          .arg(l_warnings.isEmpty() ? QString() : "\n\n" + l_warnings.join("\n")));
    emit graphChanged();
}

/// [slot] "Close Chat", after confirmation
void M1UI::AIChatPanel::closeChat(){
    if(m_chat == nullptr ||
       QMessageBox::question(this, "Close Chat", QString("Close the AI chat \"%1\"? A closed chat cannot be reopened.").arg(m_chat->text()))
           != QMessageBox::Yes) return;
    {
        M1Store::Transaction l_archive_tx(QString("Close AI chat %1").arg(m_chat->text()));
        M1Store::AIChat::closeChat(m_chat);
    }
    rebuild();
    emit graphChanged();
}
