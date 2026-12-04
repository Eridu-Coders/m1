#include "m1C_interp_aichat_widgets.h"
#include "m1C_interp_aichat.h"
#include "m1B_gemini.h"
#include "m1B_archive.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"
#include "m1B_graph_init.h"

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
#include <QClipboard>
#include <QGuiApplication>

using M1Store::Item_lv2;

/** --------------------------------------------------------------- AIChatDialogs -------------------------------------
 * @brief Confirmation of the import of the answer to a question resent by hand
 * @param p_parent parent widget
 * @param p_answer the answer (shown in the details)
 * @return true if the answer is to be imported
 */
bool M1MidPlane::AIChatDialogs::confirmImport(QWidget* p_parent, const QString& p_answer){
    QMessageBox l_box(QMessageBox::Question, "AI Chat", "Answer to the resent question received. Import it into the chat log?",
                      QMessageBox::Yes | QMessageBox::No, p_parent);
    l_box.setDetailedText(p_answer);
    return l_box.exec() == QMessageBox::Yes;
}

/**
 * @brief Invalid answer after the automatic repair: pop-up with the problems and the raw answer, which can be corrected
 * and imported (after confirmation), or the question resent, or the answer discarded
 * @param p_parent parent widget
 * @param p_answer the answer
 * @param p_errors the problems found
 * @param p_import imports a corrected answer (true if imported, else the problems found are appended to its 2nd parameter)
 * @return what the user chose (Imported: the corrected answer has been imported)
 */
M1MidPlane::AIChatDialogs::ManualChoice M1MidPlane::AIChatDialogs::manualHandling(QWidget* p_parent, const QString& p_answer,
                                                                                  const QStringList& p_errors,
                                                                                  std::function<bool(const QString&, QStringList&)> p_import){
    QDialog l_dialog(p_parent);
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
    QObject::connect(l_discard, &QPushButton::clicked, &l_dialog, &QDialog::reject);
    QObject::connect(l_retry, &QPushButton::clicked, &l_dialog, [&](){l_retry_requested = true; l_dialog.reject();});
    QObject::connect(l_import, &QPushButton::clicked, &l_dialog, [&](){
        if(QMessageBox::question(&l_dialog, "AI Chat", "Import this corrected answer into the chat log?") != QMessageBox::Yes) return;
        QStringList l_new_errors;
        if(p_import(l_answer->toPlainText(), l_new_errors)) l_dialog.accept();
        else l_errors->setPlainText(l_new_errors.join("\n"));
    });
    if(l_dialog.exec() == QDialog::Accepted) return ManualChoice::Imported;
    return l_retry_requested ? ManualChoice::Retry : ManualChoice::Discard;
}

/** --------------------------------------------------------------- AIChatContextWidget -------------------------------
 * @brief Builds the widget and fills it
 * @param p_folder the context folder's Interp (nullptr: none, see setFolder())
 * @param p_parent parent widget
 */
M1MidPlane::AIChatContextWidget::AIChatContextWidget(AIChatContextFolderInterp* p_folder, QWidget* p_parent) : QWidget(p_parent){
    QVBoxLayout* l_layout = new QVBoxLayout(this);
    l_layout->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout* l_head = new QHBoxLayout();
    l_head->addWidget(new QLabel("<b>Context</b> (items of the context folder; ticked: their lexicon entries are included)", this), 1);
    QPushButton* l_reload = new QPushButton("Reload", this);
    l_head->addWidget(l_reload);
    l_layout->addLayout(l_head);
    m_list = new QListWidget(this);
    l_layout->addWidget(m_list, 1);
    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    l_layout->addWidget(m_note);

    connect(l_reload, &QPushButton::clicked, this, &AIChatContextWidget::reload);
    connect(m_list, &QListWidget::itemChanged, this, &AIChatContextWidget::itemChanged);
    setFolder(p_folder == nullptr ? nullptr : p_folder->myself());
}

/**
 * @brief Shows another context folder
 * @param p_folder the folder (nullptr: none)
 */
void M1MidPlane::AIChatContextWidget::setFolder(M1Store::Item_lv2* p_folder){
    m_folder = p_folder;
    reload();
}

/// Interp of the folder (fetched each time: the cached one may have been replaced)
std::shared_ptr<M1MidPlane::AIChatContextFolderInterp> M1MidPlane::AIChatContextWidget::folderInterp() const{
    if(m_folder == nullptr) return nullptr;
    return std::dynamic_pointer_cast<AIChatContextFolderInterp>(Interp::getInterp(m_folder));
}

/// number of elements listed
int M1MidPlane::AIChatContextWidget::count() const{
    return m_list->count();
}

/**
 * @brief Fills the list from the folder: one line per element, with its Lexicon tick-box
 */
void M1MidPlane::AIChatContextWidget::reload(){
    m_filling = true;
    m_list->clear();
    std::shared_ptr<AIChatContextFolderInterp> l_folder = folderInterp();
    if(l_folder != nullptr){
        const QSet<unsigned long long> l_lexicon = l_folder->lexiconElements();
        for(Item_lv2* l_element : l_folder->contextElements()){
            QListWidgetItem* l_item = new QListWidgetItem(QString("%1  (Lexicon)").arg(l_element->text()), m_list);
            l_item->setFlags(l_item->flags() | Qt::ItemIsUserCheckable);
            l_item->setCheckState(l_lexicon.contains(l_element->item_id()) ? Qt::Checked : Qt::Unchecked);
            l_item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(l_element->item_id()));
        }
    }
    m_note->setText(l_folder == nullptr ? "No context folder." :
                    m_list->count() == 0 ? "Empty: drop Works, texts, <div>s or previous AI chats into the context folder." : QString());
    m_filling = false;
}

/// [slot] Lexicon tick-box of a context element: saved in its own Transaction
void M1MidPlane::AIChatContextWidget::itemChanged(QListWidgetItem* p_item){
    std::shared_ptr<AIChatContextFolderInterp> l_folder = folderInterp();
    if(m_filling || l_folder == nullptr || l_folder->chat() == nullptr) return;
    Item_lv2* l_element = Item_lv2::getExisting(M1Env::ItemID(p_item->data(Qt::UserRole).toULongLong()));
    M1Store::Transaction l_archive_tx(QString("AI chat lexicon: %1").arg(l_folder->chat()->text()));
    l_folder->setLexiconElement(l_element, p_item->checkState() == Qt::Checked);
}

/** --------------------------------------------------------------- AIChatPanel ---------------------------------------
 * @brief Builds the three pages, connects to the Interp (request flow) and asks the API for the model list
 * @param p_interp the chat's Interp
 * @param p_parent parent widget
 */
M1MidPlane::AIChatPanel::AIChatPanel(AIChatInterp* p_interp, QWidget* p_parent) : M1UI::EditPanel(p_parent), m_interp(p_interp){
    QVBoxLayout* l_layout = new QVBoxLayout(this);
    l_layout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget(this);
    l_layout->addWidget(m_stack);
    m_stack->addWidget(buildPreLaunchPage());
    m_stack->addWidget(buildOngoingPage());
    m_stack->addWidget(buildClosedPage());

    connect(m_interp, &AIChatInterp::busyChanged, this, [this](bool p_busy){
        setBusyUi(p_busy);
        emit busyChanged(p_busy);
    });
    connect(m_interp, &AIChatInterp::statusChanged, m_status, &QLabel::setText);
    connect(m_interp, &AIChatInterp::usageChanged, this, [this](){m_usage->setText(usageText());});
    connect(m_interp, &AIChatInterp::cycleImported, this, &AIChatPanel::cycleImported);
    connect(m_interp, &AIChatInterp::modelsChanged, this, [this](){
        if(m_interp->state() != AIChatInterp::State::PreLaunch) return;
        m_filling = true;
        fillModelCombo();
        m_filling = false;
    });
    m_interp->requestModels();
    rebuild();
}

/// the chat (nullptr once detached)
M1Store::Item_lv2* M1MidPlane::AIChatPanel::chat() const{
    return m_interp == nullptr ? nullptr : m_interp->myself();
}

/// pre-launch page
QWidget* M1MidPlane::AIChatPanel::buildPreLaunchPage(){
    QWidget* l_page = new QWidget(this);
    QVBoxLayout* l_layout = new QVBoxLayout(l_page);

    QHBoxLayout* l_instr_head = new QHBoxLayout();
    l_instr_head->addWidget(new QLabel("<b>System instructions</b> (the output format rules, example and context are added to them)", l_page), 1);
    QPushButton* l_reset = new QPushButton("Reset to Default", l_page);
    l_instr_head->addWidget(l_reset);
    l_layout->addLayout(l_instr_head);
    m_instructions = new QPlainTextEdit(l_page);
    l_layout->addWidget(m_instructions, 3);

    m_context = new AIChatContextWidget(m_interp->contextFolderInterp().get(), l_page);
    l_layout->addWidget(m_context, 2);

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

    connect(l_reset, &QPushButton::clicked, this, [this](){m_instructions->setPlainText(AIChatInterp::defaultInstructions());});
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
QWidget* M1MidPlane::AIChatPanel::buildOngoingPage(){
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
    connect(m_cancel, &QPushButton::clicked, this, [this](){if(m_interp != nullptr) m_interp->cancel();});
    connect(m_refresh_ctx, &QPushButton::clicked, this, &AIChatPanel::refreshContext);
    connect(m_close, &QPushButton::clicked, this, &AIChatPanel::closeChat);
    return l_page;
}

/// closed page
QWidget* M1MidPlane::AIChatPanel::buildClosedPage(){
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
 * @brief Fills the page of the current state of the chat (nothing while a request is in progress)
 */
void M1MidPlane::AIChatPanel::rebuild(){
    if(m_interp == nullptr || m_interp->isBusy()) return;
    Item_lv2* l_chat = chat();
    const AIChatInterp::State l_state = m_interp->state();
    if(l_state == AIChatInterp::State::PreLaunch){
        m_stack->setCurrentIndex(0);
        m_filling = true;
        m_instructions->setPlainText(l_chat->getField(M1Env::AICHAT_INSTRUCTIONS_SIID));
        m_filling = false;
        fillPreLaunch();
    }
    else if(l_state == AIChatInterp::State::Ongoing){
        m_stack->setCurrentIndex(1);
        m_ongoing_title->setText(QString("<b>%1</b> &mdash; %2, thinking %3")
                                     .arg(QString(l_chat->text()).toHtmlEscaped(), l_chat->getField(M1Env::AICHAT_MODEL_SIID),
                                          l_chat->getField(M1Env::AICHAT_THINKING_SIID)));
        m_status->clear();
        m_usage->setText(usageText());
        showLatestCycle(m_view);
    }
    else if(l_state == AIChatInterp::State::Closed){
        m_stack->setCurrentIndex(2);
        m_closed_label->setText(QString("<b>%1</b> (closed)<br>%2").arg(QString(l_chat->text()).toHtmlEscaped(), usageText()));
        showLatestCycle(m_closed_view);
    }
}

/// pre-launch page: context list, combos, warnings (the instructions are left as they are)
void M1MidPlane::AIChatPanel::fillPreLaunch(){
    Item_lv2* l_chat = chat();
    if(l_chat == nullptr) return;
    m_filling = true;
    QStringList l_warnings;

    m_context->setFolder(m_interp->contextFolder());
    if(m_context->count() == 0) l_warnings.append("The context folder is empty: the chat will have no context documents.");

    fillModelCombo();
    m_thinking->setCurrentText(l_chat->getField(M1Env::AICHAT_THINKING_SIID));

    m_example->clear();
    m_example->addItem("(none)", QString());
    const QString l_current_example = l_chat->getField(M1Env::AICHAT_EXAMPLE_SIID);
    for(Item_lv2* l_cycle : AIChatInterp::exampleCycles()){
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
void M1MidPlane::AIChatPanel::fillModelCombo(){
    const QString l_current = chat() != nullptr ? chat()->getField(M1Env::AICHAT_MODEL_SIID) : QString();
    QStringList l_models = AIChatInterp::models();
    const QString l_default = M1Store::GeminiBackend::settings().value("gemini/default_model").toString();
    if(l_default.length() > 0 && !l_models.contains(l_default)) l_models.prepend(l_default);
    if(l_current.length() > 0 && l_current != M1Store::GeminiBackend::MANUAL_RELAY_MODEL && !l_models.contains(l_current))
        l_models.prepend(l_current);
    l_models.append(M1Store::GeminiBackend::MANUAL_RELAY_MODEL);
    m_model->clear();
    m_model->addItems(l_models);
    m_model->setCurrentText(l_current.length() > 0 ? l_current : l_default);
}

/**
 * @brief Saves a field of the chat in its own Transaction (nothing if unchanged)
 * @param p_value the new value
 * @param p_field_siid the field type
 * @param p_what what it is (transaction label)
 */
void M1MidPlane::AIChatPanel::saveField(const QString& p_value, unsigned short p_field_siid, const QString& p_what){
    Item_lv2* l_chat = chat();
    if(m_filling || l_chat == nullptr || l_chat->getField(p_field_siid) == p_value) return;
    M1Store::Transaction l_archive_tx(QString("AI chat %1: %2").arg(p_what, l_chat->text()));
    l_chat->setFieldEdge(p_value, p_field_siid);
}

/// saves the instructions of a pre-launch chat if they were changed
void M1MidPlane::AIChatPanel::saveInstructions(){
    if(m_interp == nullptr || m_interp->state() != AIChatInterp::State::PreLaunch) return;
    saveField(m_instructions->toPlainText(), M1Env::AICHAT_INSTRUCTIONS_SIID, "instructions");
}

/**
 * @brief The panel is hidden (other tab, other item selected): unsaved instructions are saved
 */
void M1MidPlane::AIChatPanel::hideEvent(QHideEvent* p_event){
    saveInstructions();
    M1UI::EditPanel::hideEvent(p_event);
}

/// [slot] "Start Chat": settings saved, pre-launch --> ongoing (context snapshot taken)
void M1MidPlane::AIChatPanel::startChat(){
    if(m_interp == nullptr) return;
    saveInstructions();
    {
        M1Store::Transaction l_archive_tx(QString("Start AI chat %1").arg(chat()->text()));
        m_interp->startChat();
    }
    rebuild();
    emit graphChanged();
}

/// usage totals of the chat (+ last request)
QString M1MidPlane::AIChatPanel::usageText() const{
    Item_lv2* l_chat = chat();
    if(l_chat == nullptr) return QString();
    QString l_ret = QString("Totals: prompt %1 tokens (%2 cached), output %3 tokens, about $%4")
                        .arg(l_chat->getField(M1Env::AICHAT_PROMPT_TOKENS_SIID).toLongLong())
                        .arg(l_chat->getField(M1Env::AICHAT_CACHED_TOKENS_SIID).toLongLong())
                        .arg(l_chat->getField(M1Env::AICHAT_OUTPUT_TOKENS_SIID).toLongLong())
                        .arg(l_chat->getField(M1Env::AICHAT_COST_SIID).toDouble(), 0, 'f', 3);
    const M1Store::GeminiBackend::Usage& l_last = m_interp->lastUsage();
    if(l_last.m_prompt > 0)
        l_ret = QString("Last request: prompt %1 tokens (%2 cached), output %3 + %4 thinking tokens.<br>")
                    .arg(l_last.m_prompt).arg(l_last.m_cached).arg(l_last.m_output).arg(l_last.m_thoughts) + l_ret;
    return l_ret;
}

/// shows the latest cycle of the chat log in a view
void M1MidPlane::AIChatPanel::showLatestCycle(QWebEngineView* p_view){
    const QList<Item_lv2*> l_cycles = AIChatInterp::cycles(m_interp->chatLog());
    if(l_cycles.isEmpty()) p_view->setHtml("<p><i>No cycle yet.</i></p>");
    else p_view->setHtml(Interp::pageHtml(l_cycles.last()));
}

/**
 * @brief Busy state of the widgets: prompt and buttons, Cancel
 * @param p_busy true while a request is in progress
 */
void M1MidPlane::AIChatPanel::setBusyUi(bool p_busy){
    m_prompt->setReadOnly(p_busy);
    m_submit->setEnabled(!p_busy);
    m_refresh_ctx->setEnabled(!p_busy);
    m_close->setEnabled(!p_busy);
    m_cancel->setVisible(p_busy);
}

/// [slot] "Submit Prompt": manual relay dialog, or Gemini request (run by the Interp)
void M1MidPlane::AIChatPanel::submitPrompt(){
    const QString l_question = m_prompt->toPlainText().trimmed();
    if(m_interp == nullptr || l_question.isEmpty()) return;
    if(chat()->getField(M1Env::AICHAT_MODEL_SIID) == M1Store::GeminiBackend::MANUAL_RELAY_MODEL){
        AIChatRelayDialog l_dialog(m_interp, this, l_question);
        if(l_dialog.exec() == QDialog::Accepted && l_dialog.newCycle() != nullptr){
            m_status->setText("Answer imported.");
            cycleImported();
        }
        return;
    }
    m_interp->submit(l_question);
}

/// a new cycle is in the chat log: prompt cleared, cycle shown, trees rebuilt
void M1MidPlane::AIChatPanel::cycleImported(){
    m_prompt->clear();
    m_usage->setText(usageText());
    showLatestCycle(m_view);
    emit graphChanged();
}

/// [slot] "Refresh Context": new snapshot of the context folder
void M1MidPlane::AIChatPanel::refreshContext(){
    if(m_interp == nullptr) return;
    QStringList l_warnings;
    int l_size = 0;
    {
        M1Store::Transaction l_archive_tx(QString("Refresh context of AI chat %1").arg(chat()->text()));
        l_size = m_interp->refreshContext(l_warnings);
    }
    QMessageBox::information(this, "Refresh Context", QString("Context snapshot: %1 characters (about %2 tokens).%3")
                                                          .arg(l_size).arg(l_size / 4)
                                                          .arg(l_warnings.isEmpty() ? QString() : "\n\n" + l_warnings.join("\n")));
    emit graphChanged();
}

/// [slot] "Close Chat", after confirmation
void M1MidPlane::AIChatPanel::closeChat(){
    if(m_interp == nullptr ||
       QMessageBox::question(this, "Close Chat", QString("Close the AI chat \"%1\"? A closed chat cannot be reopened.").arg(chat()->text()))
           != QMessageBox::Yes) return;
    {
        M1Store::Transaction l_archive_tx(QString("Close AI chat %1").arg(chat()->text()));
        m_interp->closeChat();
    }
    rebuild();
    emit graphChanged();
}

/** --------------------------------------------------------------- AIChatRelayDialog ---------------------------------
 * @brief Builds the dialog for an ongoing chat
 * @param p_interp the chat's Interp (the chat must be ongoing)
 * @param p_parent parent widget
 * @param p_question initial question (e.g. typed in the AI Chat panel)
 */
M1MidPlane::AIChatRelayDialog::AIChatRelayDialog(AIChatInterp* p_interp, QWidget* p_parent, const QString& p_question) :
    QDialog(p_parent), m_interp(p_interp){
    setWindowTitle(QString("Manual relay: %1").arg(p_interp->myself()->text()));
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
void M1MidPlane::AIChatRelayDialog::setStatus(const QString& p_text, const bool p_error){
    m_status->setStyleSheet(p_error ? "color: #b00; font-weight: bold;" : "");
    m_status->setText(p_text);
}

/**
 * @brief "Copy Request to Clipboard": builds the request for the current question, puts it on the clipboard and
 * freezes the question (the imported cycle must hold the question actually sent)
 */
void M1MidPlane::AIChatRelayDialog::copyRequest(){
    const QString l_question = m_question->toPlainText().trimmed();
    if(l_question.isEmpty()){
        setStatus("Type a question first.", true);
        return;
    }
    const QString l_request = m_interp->relayRequest(l_question);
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
void M1MidPlane::AIChatRelayDialog::importAnswer(){
    const QString l_answer = AIChatInterp::extractAnswer(m_answer->toPlainText());
    // after a failed repair, the answer is corrected by hand: its import is confirmed first
    if(m_failures >= 2 &&
       QMessageBox::question(this, "Import Answer", "This answer has been corrected by hand. Import it into the chat log?") != QMessageBox::Yes)
        return;

    QStringList l_errors;
    Item_lv2* l_cycle = m_interp->importCycle(m_sent_question, l_answer, l_errors);
    if(l_cycle == nullptr){
        m_failures++;
        m_errors->setPlainText(l_errors.join("\n"));
        m_errors->show();
        if(m_failures == 1){
            QGuiApplication::clipboard()->setText(AIChatInterp::repairRequest(l_answer, l_errors));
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
