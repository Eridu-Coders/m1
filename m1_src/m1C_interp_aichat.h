#ifndef M1C_INTERP_AICHAT_H
#define M1C_INTERP_AICHAT_H

#include "m1C_interp.h"
#include "m1B_gemini.h"

#include <QPointer>
#include <QSet>
#include <QMap>

namespace M1MidPlane{

class AIChatPanel;
class AIChatContextWidget;
class AIChatContextFolderInterp;

/**
 * @brief Interp of the AI chats (AICHT vertices): life cycle, conversation cycles, requests to the chatbot, "AI Chat" panel
 *
 * An AI chat is a Work-like vertex (types AICHT + one state type) owning, below its auto edge, a context folder (AICFL,
 * see AIChatContextFolderInterp) and, at its bottom, a "Chat log" text (TEXT_, text --BLNGS--> chat) receiving the
 * <div type="cycle"> of the conversation as they are committed (see appendCycle()). Its settings and statistics are
 * fields (AICMD, AICSI, ...).
 *
 * Life cycle: pre-launch (AICPL) --> ongoing (AICON, see startChat()) --> closed (AICCL, see closeChat()). A closed chat
 * cannot be reopened. Ongoing chats started more than 24 hours ago are closed at startup (see closeStaleChats()).
 *
 * Example cycles: <div type="cycle"> nodes typed CYCEX (listed under the CYCEX type vertex, in that order), see
 * ExampleCycleInterp.
 *
 * The Interp also holds the request in progress (Gemini backend, current question, repair state), so that it survives
 * the panel (see keepInCache()). Its edit widget is the AIChatPanel (one per chat, kept while the Interp lives).
 *
 * Every method writing to the graph must be called inside a M1Store::Transaction, unless stated otherwise.
 */
class AIChatInterp : public Interp{
    Q_OBJECT
public:
    /// life cycle state of an AI chat
    enum class State{PreLaunch, Ongoing, Closed, NotAChat};

    /// default model of new chats
    static const char* DEFAULT_MODEL;
    /// default thinking level of new chats
    static const char* DEFAULT_THINKING_LEVEL;
    static const QString& defaultInstructions();

    static void init();
    static AIChatInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);
    static std::shared_ptr<AIChatInterp> of(M1Store::Item_lv2* p_chat);

    // chat-independent helpers
    static bool isChat(const M1Store::Item_lv2* p_item);
    static M1Store::Item_lv2* createChat(M1Store::Item_lv2* p_parent, const QString& p_title);
    static State stateOf(const M1Store::Item_lv2* p_chat);
    static QString stateName(State p_state);
    static int closeStaleChats();
    static M1Store::Item_lv2* chatLogOf(const M1Store::Item_lv2* p_chat);
    static bool isCycle(const M1Store::Item_lv2* p_item);
    static int nextCycleNumber(const M1Store::Item_lv2* p_chat_log);
    static QList<M1Store::Item_lv2*> cycles(const M1Store::Item_lv2* p_chat_log);
    static void cycleParts(const M1Store::Item_lv2* p_cycle, QString& p_question, QString& p_answer);
    static QString questionToTei(const QString& p_question);
    static const QMap<QString, QStringList>& answerWhitelist();
    static bool checkAnswerFragment(const QString& p_answer_xml, QStringList& p_errors, const QSet<QString>& p_keys = QSet<QString>());
    static QString outputRules(const bool p_with_keys);
    static QStringList lexiconKeys(const QString& p_context);
    static QString repairRequest(const QString& p_answer_xml, const QStringList& p_errors);
    static QString extractAnswer(const QString& p_reply);
    static bool isExampleCycle(const M1Store::Item_lv2* p_div);
    static void setExampleCycle(M1Store::Item_lv2* p_div, const bool p_example);
    static QList<M1Store::Item_lv2*> exampleCycles();

    AIChatInterp(M1Store::Item_lv2* p_myself);
    ~AIChatInterp();
    virtual QString className() {return "AIChatInterp";}
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    virtual QString getHtmlVirtual();
    virtual QWidget* get_edit_widget();
    /// a chat awaiting an answer must survive cache clearing (it holds the request)
    virtual bool keepInCache(){return isBusy();}

    // life cycle
    State state() const {return stateOf(m_myself);}
    QString model() const;
    void startChat();
    void closeChat();

    // parts of the chat
    M1Store::Item_lv2* contextFolder() const;
    std::shared_ptr<AIChatContextFolderInterp> contextFolderInterp() const;
    M1Store::Item_lv2* chatLog() const {return chatLogOf(m_myself);}
    M1Store::Item_lv2* exampleCycle() const;

    // cycles
    M1Store::Item_lv2* appendCycle(const QString& p_question, const QString& p_answer_xml, QStringList& p_errors);
    M1Store::Item_lv2* importCycle(const QString& p_question, const QString& p_answer_xml, QStringList& p_errors);

    // requests
    QString systemPrompt();
    QList<QPair<QString, QString>> requestTurns(const QString& p_question) const;
    void addUsage(const qint64 p_prompt, const qint64 p_cached, const qint64 p_output, const double p_cost);
    void countTokens();
    QString tokenCountText(const qint64 p_tokens) const;
    static QString cacheShare(const qint64 p_prompt, const qint64 p_cached);
    // prompt drafts: text of the prompt area of each chat, in its AICDF field (see draft())
    static QString draft(const M1Store::Item_lv2* p_chat);
    static void setDraft(M1Store::Item_lv2* p_chat, const QString& p_text);

    // context (snapshot in the AICCN field)
    int refreshContext(QStringList& p_warnings);
    QString context();
    QMap<QString, M1Store::Item_lv2*> contextLexicon();

    // request in progress (Gemini backend)
    static const QStringList& models(){return cm_models;}
    void requestModels();
    /// a request is in progress (from submit() to the import or failure of its answer, repair request included)
    bool isBusy() const {return m_busy;}
    void submit(const QString& p_question);
    void cancel();
    const M1Store::GeminiBackend::Usage& lastUsage() const {return m_last_usage;}
signals:
    /// a request started (true) or ended (false)
    void busyChanged(bool p_busy);
    /// progress of the request in progress (status line)
    void statusChanged(const QString& p_status);
    /// a request has been sent to the API (true) / its answer is complete or it failed (false): wait pop-up
    void waitingChanged(bool p_waiting);
    /// the usage totals have changed
    void usageChanged();
    /// a new cycle has been imported into the chat log
    void cycleImported();
    /// the draft of the prompt area was changed by the Interp (unanswered question given back, see questionNotAnswered())
    void draftChanged();
    /// the model list of the API has arrived (see models())
    void modelsChanged();
    /// result of countTokens(): prompt tokens of the next request (-1 on failure, with the reason in p_error)
    void tokensCounted(qint64 p_tokens, const QString& p_error);
private:
    /// models listed by the API (empty until listed, or if listing failed), shared by all chats
    static QStringList cm_models;
    static bool cm_models_requested;

    QPointer<AIChatPanel> m_panel;                  ///< edit widget (created by get_edit_widget())
    M1Store::GeminiBackend* m_backend = nullptr;    ///< created on first use
    bool m_busy = false;                            ///< see isBusy()
    QString m_question;                             ///< question of the cycle in progress
    void questionNotAnswered();
    bool m_repair_sent = false;                     ///< the automatic repair request has been sent for this question
    bool m_manual_retry = false;                    ///< the question was resent by hand --> the answer must be accepted
    M1Store::GeminiBackend::Usage m_last_usage;     ///< usage of the last request

    M1Store::GeminiBackend* backend();
    QWidget* dialogParent() const;
    void send(const QList<QPair<QString, QString>>& p_turns);
    bool tryImport(const QString& p_answer, QStringList& p_errors);
    void setBusy(bool p_busy);
    void onFinished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage);
    void onFailed(const QString& p_error);
};

/**
 * @brief Interp of the context folder of an AI chat (AICFL): the documents the conversation is about
 *
 * Its elements are the targets of its OWNS edges: Works, texts, TEI nodes, previous AI chats, text files (FSFIL), other folders. They are
 * exported as one TEI document (see buildContext()), followed by the lexicon entries of the elements whose Lexicon box is
 * ticked (AICLX field of the chat, see lexiconElements()).
 *
 * HTML: the context as it is (or would be) sent. Edit widget: the elements with their Lexicon tick-boxes (AIChatContextWidget).
 */
class AIChatContextFolderInterp : public Interp{
    Q_OBJECT
public:
    static AIChatContextFolderInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    AIChatContextFolderInterp(M1Store::Item_lv2* p_myself);
    ~AIChatContextFolderInterp();
    virtual QString className() {return "AIChatContextFolderInterp";}
    virtual QString getHtmlVirtual();
    virtual QWidget* get_edit_widget();

    M1Store::Item_lv2* chat() const;
    QList<M1Store::Item_lv2*> contextElements() const;
    QString buildContext(QStringList& p_warnings) const;
    QSet<unsigned long long> lexiconElements() const;
    QList<M1Store::Item_lv2*> lexiconEntries() const;
    void setLexiconElement(const M1Store::Item_lv2* p_element, const bool p_lexicon);
private:
    QPointer<AIChatContextWidget> m_widget;     ///< edit widget (created by get_edit_widget())

    static QString contextElementTei(const M1Store::Item_lv2* p_item, const int p_indent, QSet<unsigned long long>& p_visited,
                                     QStringList& p_warnings);
    static void collectLexicon(const M1Store::Item_lv2* p_item, QSet<unsigned long long>& p_visited,
                               QList<M1Store::Item_lv2*>& p_entries, QSet<unsigned long long>& p_entry_ids);
    static QString entryTei(const M1Store::Item_lv2* p_entry, const int p_n);
};

/**
 * @brief Interp of the example cycles (<div type="cycle"> typed CYCEX): a TEI <div>, with a banner and its own icon
 */
class ExampleCycleInterp : public TEI_DivInterp{
    Q_OBJECT
public:
    static ExampleCycleInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    ExampleCycleInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "ExampleCycleInterp";}
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge=nullptr);
    virtual QString getHtmlVirtual();
};

/**
 * @brief Interp of the chat logs (texts typed AICHL in addition to TEXT_, see AIChatInterp::createChat()): an ordinary
 * text (all of TextInterp's functionality), distinguished by its class only
 */
class ChatLogInterp : public TextInterp{
    Q_OBJECT
public:
    static ChatLogInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);

    ChatLogInterp(M1Store::Item_lv2* p_myself);
    virtual QString className() {return "ChatLogInterp";}
};

} // namespace M1MidPlane

#endif // M1C_INTERP_AICHAT_H
