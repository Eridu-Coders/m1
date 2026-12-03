#ifndef M1B_AICHAT_H
#define M1B_AICHAT_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QSet>
#include "m1A_env.h"

namespace M1Store{

class Item_lv2;

/**
 * @brief Graph side of the AI chats (AICHT nodes): creation, life cycle, cycles, example cycles
 *
 * An AI chat is a Work-like vertex (types AICHT + one state type) owning, below its auto edge, a context folder (AICFL)
 * and, at its bottom, a "Chat log" text (TEXT_, text --BLNGS--> chat) receiving the <div type="cycle"> of the
 * conversation as they are committed (see appendCycle()). Its settings and statistics are fields (AICMD, AICSI, ...).
 *
 * Life cycle: pre-launch (AICPL) --> ongoing (AICON, see startChat()) --> closed (AICCL, see closeChat()). A closed chat
 * cannot be reopened. Ongoing chats started more than 24 hours ago are closed at startup (see closeStaleChats()).
 *
 * Example cycles: <div type="cycle"> nodes typed CYCEX (listed under the CYCEX type vertex, in that order).
 *
 * Every method writing to the graph must be called inside a M1Store::Transaction.
 */
class AIChat{
public:
    /// life cycle state of an AI chat
    enum class State{PreLaunch, Ongoing, Closed, NotAChat};

    /// default model of new chats
    static const char* DEFAULT_MODEL;
    /// default thinking level of new chats
    static const char* DEFAULT_THINKING_LEVEL;
    /// default system instructions of new chats (editable per chat, AICSI field)
    static const QString& defaultInstructions();

    static bool isChat(const Item_lv2* p_item);
    static Item_lv2* createChat(Item_lv2* p_parent, const QString& p_title);
    static State state(const Item_lv2* p_chat);
    static QString stateName(State p_state);
    static void startChat(Item_lv2* p_chat);
    static void closeChat(Item_lv2* p_chat);
    static int closeStaleChats();

    static Item_lv2* contextFolder(const Item_lv2* p_chat);
    static Item_lv2* chatLog(const Item_lv2* p_chat);

    static bool isCycle(const Item_lv2* p_item);
    static int nextCycleNumber(const Item_lv2* p_chat_log);
    static QString questionToTei(const QString& p_question);
    static const QMap<QString, QStringList>& answerWhitelist();
    static bool checkAnswerFragment(const QString& p_answer_xml, QStringList& p_errors);
    static Item_lv2* appendCycle(Item_lv2* p_chat, const QString& p_question, const QString& p_answer_xml, QStringList& p_errors);
    static Item_lv2* importCycle(Item_lv2* p_chat, const QString& p_question, const QString& p_answer_xml, QStringList& p_errors);

    static bool isExampleCycle(const Item_lv2* p_div);
    static void setExampleCycle(Item_lv2* p_div, const bool p_example);
    static QList<Item_lv2*> exampleCycles();
    static Item_lv2* exampleCycle(const Item_lv2* p_chat);

    // requests (phase 2: manual relay; the same parts will feed the Gemini backend)
    static QList<Item_lv2*> cycles(const Item_lv2* p_chat_log);
    static void cycleParts(const Item_lv2* p_cycle, QString& p_question, QString& p_answer);
    static QString outputRules();
    static QString systemPrompt(const Item_lv2* p_chat);
    static QString relayRequest(const Item_lv2* p_chat, const QString& p_question);
    static QString repairRequest(const QString& p_answer_xml, const QStringList& p_errors);
    static QString extractAnswer(const QString& p_reply);

    // context (snapshot in the AICCN field)
    static QList<Item_lv2*> contextElements(const Item_lv2* p_chat);
    static QString buildContext(const Item_lv2* p_chat, QStringList& p_warnings);
    static int refreshContext(Item_lv2* p_chat, QStringList& p_warnings);
    static QString context(const Item_lv2* p_chat);
    static QSet<unsigned long long> lexiconElements(const Item_lv2* p_chat);
    static void setLexiconElement(Item_lv2* p_chat, const Item_lv2* p_element, const bool p_lexicon);

    // Gemini requests
    static QList<QPair<QString, QString>> requestTurns(const Item_lv2* p_chat, const QString& p_question);
    static void addUsage(Item_lv2* p_chat, const qint64 p_prompt, const qint64 p_cached, const qint64 p_output, const double p_cost);
private:
    static void collectLexicon(const Item_lv2* p_item, QSet<unsigned long long>& p_visited,
                               QList<Item_lv2*>& p_entries, QSet<unsigned long long>& p_entry_ids);
    static QString entryTei(const Item_lv2* p_entry, const int p_n);
    static QString contextElementTei(const Item_lv2* p_item, const int p_indent, QSet<unsigned long long>& p_visited, QStringList& p_warnings);
};

} // namespace M1Store

#endif // M1B_AICHAT_H
