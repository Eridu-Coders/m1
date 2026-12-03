#include "m1B_aichat.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"
#include "m1B_graph_init.h"
#include "m1B_tei_interface.h"
#include "m1B_tei_export.h"
#include "m1B_gemini.h"
#include <QSettings>
#include "m1B_archive.h"
#include "m1A_env.h"

#include <QTemporaryFile>
#include <QXmlStreamReader>
#include <QDateTime>
#include <QRegularExpression>
#include <QLoggingCategory>
#include <cstdio>

Q_LOGGING_CATEGORY(g_cat_aichat, "store.aichat")

using M1Store::InsertionPoint;

const char* M1Store::AIChat::DEFAULT_MODEL = "gemini-4-carbon";
const char* M1Store::AIChat::DEFAULT_THINKING_LEVEL = "high";

/**
 * @brief Default system instructions of a new chat (copied into its AICSI field at creation, then editable)
 *
 * Only the human-editable part: the output format rules (TEI tag whitelist, example cycle) and the context package are
 * added when a request is built.
 * @return the default instructions
 */
const QString& M1Store::AIChat::defaultInstructions(){
    static const QString ls_instructions = QString(
        "You are taking part in a conversation recorded in a TEI XML database.\n"
        "\n"
        "Stance: answer as someone who holds the worldview expressed in the context documents provided below. "
        "Treat their premises as true; do not argue against them or balance them with outside views unless the "
        "question explicitly asks for it.\n"
        "\n"
        "Accuracy: factual claims (dates, quotations, sources) must still be accurate. If the context says nothing "
        "on a point, say so rather than invent.\n"
        "\n"
        "Grounding: where possible, ground your answer in the context and point to the relevant work or section.");
    return ls_instructions;
}

/**
 * @brief Tells whether an item is an AI chat (full vertex typed AICHT)
 * @param p_item the item to test (nullptr allowed)
 * @return true if it is an AI chat
 */
bool M1Store::AIChat::isChat(const Item_lv2* p_item){
    return p_item != nullptr && p_item->isFullVertex() && p_item->isOfType(M1Env::AICHAT_SIID);
}

/**
 * @brief Creates a new AI chat in the pre-launch state
 *
 * The chat (types AICHT + AICPL) is owned by p_parent (unless p_parent is the AICHT type vertex itself, which already
 * lists it through ITO). It owns, below its auto edge, an empty "Context" folder (AICFL) and, at its bottom, an empty
 * "Chat log" text (TEXT_, text --BLNGS--> chat). Fields: model (DEFAULT_MODEL), thinking level (DEFAULT_THINKING_LEVEL),
 * system instructions (defaultInstructions()) and, if any, the first example cycle (see exampleCycles()).
 * Call it inside a Transaction.
 * @param p_parent the vertex the chat is created under
 * @param p_title the label of the chat
 * @return the new chat
 */
M1Store::Item_lv2* M1Store::AIChat::createChat(Item_lv2* p_parent, const QString& p_title){
    Item_lv2* l_chat = Item_lv2::getNew(M1Env::FULL_VERTEX, p_title);
    l_chat->setType(M1Env::AICHAT_SIID);
    l_chat->setType(M1Env::AICHAT_PRELAUNCH_SIID);
    if(p_parent != nullptr && p_parent->item_id() != Item_lv2::getExisting(M1Env::AICHAT_SIID)->item_id())
        p_parent->linkTo(l_chat, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    // chat log: text --BLNGS--> chat, at the bottom of the chat (same placement as a text in its work)
    Item_lv2* l_log = Item_lv2::getNew(M1Env::FULL_VERTEX, "Chat log");
    l_log->setType(M1Env::TEXT_SIID);
    l_log->linkTo(l_chat, M1Env::BLNGS_SIID, InsertionPoint::at_top, InsertionPoint::at_bottom);

    // context folder: descending edge below the auto edge of the chat
    Item_lv2* l_context = Item_lv2::getNew(M1Env::FULL_VERTEX, "Context");
    l_context->setType(M1Env::AICHAT_CONTEXT_FLDR_SIID);
    l_chat->linkTo(l_context, M1Env::OWNS_SIID, InsertionPoint::below_auto, InsertionPoint::at_top);

    l_chat->setFieldEdge(GeminiBackend::settings().value("gemini/default_model", DEFAULT_MODEL).toString(), M1Env::AICHAT_MODEL_SIID);
    l_chat->setFieldEdge(DEFAULT_THINKING_LEVEL, M1Env::AICHAT_THINKING_SIID);
    l_chat->setFieldEdge(defaultInstructions(), M1Env::AICHAT_INSTRUCTIONS_SIID);
    QList<Item_lv2*> l_examples = exampleCycles();
    if(!l_examples.isEmpty()) l_chat->setFieldEdge(QString::number(l_examples.first()->item_id()), M1Env::AICHAT_EXAMPLE_SIID);

    qCDebug(g_cat_aichat) << "New AI chat" << l_chat->dbgShort();
    return l_chat;
}

/**
 * @brief Gets the life cycle state of an AI chat, from its state type (AICPL, AICON or AICCL)
 * @param p_chat the chat
 * @return its state, or State::NotAChat if p_chat is not an AI chat (or has no state type)
 */
M1Store::AIChat::State M1Store::AIChat::state(const Item_lv2* p_chat){
    if(!isChat(p_chat)) return State::NotAChat;
    if(p_chat->isOfType(M1Env::AICHAT_CLOSED_SIID)) return State::Closed;
    if(p_chat->isOfType(M1Env::AICHAT_ONGOING_SIID)) return State::Ongoing;
    if(p_chat->isOfType(M1Env::AICHAT_PRELAUNCH_SIID)) return State::PreLaunch;
    return State::NotAChat;
}

/**
 * @brief Display name of a state
 * @param p_state the state
 * @return "pre-launch", "ongoing", "closed" or "not a chat"
 */
QString M1Store::AIChat::stateName(State p_state){
    switch(p_state){
    case State::PreLaunch: return "pre-launch";
    case State::Ongoing:   return "ongoing";
    case State::Closed:    return "closed";
    default:               return "not a chat";
    }
}

/**
 * @brief Pre-launch --> ongoing. The creation date is reset to now, so that the 24-hour limit (closeStaleChats()) counts
 * from the start of the conversation. Nothing is done if the chat is not in the pre-launch state. Call it inside a Transaction.
 * @param p_chat the chat
 */
void M1Store::AIChat::startChat(Item_lv2* p_chat){
    if(state(p_chat) != State::PreLaunch) return;
    p_chat->unsetType(M1Env::AICHAT_PRELAUNCH_SIID);
    p_chat->setType(M1Env::AICHAT_ONGOING_SIID);
    p_chat->setCD2Now_lv1();
    // context snapshot (see refreshContext())
    QStringList l_warnings;
    refreshContext(p_chat, l_warnings);
}

/**
 * @brief Pre-launch or ongoing --> closed (final: a closed chat cannot be reopened). Nothing is done if the chat is
 * already closed or is not a chat. Call it inside a Transaction.
 * @param p_chat the chat
 */
void M1Store::AIChat::closeChat(Item_lv2* p_chat){
    State l_state = state(p_chat);
    if(l_state == State::Closed || l_state == State::NotAChat) return;
    p_chat->unsetType(l_state == State::Ongoing ? M1Env::AICHAT_ONGOING_SIID : M1Env::AICHAT_PRELAUNCH_SIID);
    p_chat->setType(M1Env::AICHAT_CLOSED_SIID);
    p_chat->setLMD2Now_lv1();
}

/**
 * @brief Closes the ongoing chats started more than 24 hours ago (creation date, reset by startChat()), with a warning on stdout
 *
 * Pre-launch chats never expire. The chats are those listed under the AICHT type vertex (live ITO edges).
 * Opens its own Transaction if (and only if) at least one chat is closed.
 * @return the number of chats closed
 */
int M1Store::AIChat::closeStaleChats(){
    const QDateTime l_limit = QDateTime::currentDateTime().addSecs(-24 * 3600);
    QList<Item_lv2*> l_stale;
    Item_lv2* l_type = Item_lv2::getExisting(M1Env::AICHAT_SIID);
    for(Item_lv2_iterator l_it = l_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            Item_lv2* l_chat = l_it.at()->getTarget_lv2();
            if(state(l_chat) == State::Ongoing && l_chat->creationDate() < l_limit) l_stale.append(l_chat);
        }
    if(l_stale.isEmpty()) return 0;

    M1Store::Transaction l_archive_tx(QString("Auto-close of %1 AI chat(s)").arg(l_stale.size()));
    for(Item_lv2* l_chat : std::as_const(l_stale)){
        printf("WARNING: AI chat \"%s\" started on %s has been closed (more than 24 hours old)\n",
               QString(l_chat->text()).toUtf8().constData(),
               l_chat->creationDate().toString("dd/MM/yyyy hh:mm").toUtf8().constData());
        closeChat(l_chat);
    }
    fflush(stdout);
    return l_stale.size();
}

/**
 * @brief Gets the context folder of a chat: target of its first live OWNS edge leading to an AICFL vertex
 * @param p_chat the chat
 * @return the context folder, or nullptr if none
 */
M1Store::Item_lv2* M1Store::AIChat::contextFolder(const Item_lv2* p_chat){
    if(!isChat(p_chat)) return nullptr;
    for(Item_lv2_iterator l_it = p_chat->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::AICHAT_CONTEXT_FLDR_SIID))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief Gets the chat log of a chat: target of its first live OWNS edge leading to a text (TEXT_)
 * @param p_chat the chat
 * @return the chat log text, or nullptr if none
 */
M1Store::Item_lv2* M1Store::AIChat::chatLog(const Item_lv2* p_chat){
    if(!isChat(p_chat)) return nullptr;
    for(Item_lv2_iterator l_it = p_chat->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_SIID))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief Tells whether an item is a conversation cycle: a <div> (TXDIV) whose @type is "cycle"
 * @param p_item the item to test (nullptr allowed)
 * @return true if it is a cycle
 */
bool M1Store::AIChat::isCycle(const Item_lv2* p_item){
    return p_item != nullptr && p_item->isFullVertex() && p_item->isOfType(M1Env::TEXT_DIV_SIID) &&
           p_item->getField(M1Env::TEI_TYPE_ATTR_SIID) == QString("cycle");
}

/**
 * @brief Number of the next cycle of a chat log: highest numeric @n of the cycles it owns + 1 (1 if none)
 * @param p_chat_log the chat log text
 * @return the next cycle number
 */
int M1Store::AIChat::nextCycleNumber(const Item_lv2* p_chat_log){
    int l_max = 0;
    for(Item_lv2_iterator l_it = p_chat_log->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) && isCycle(l_it.at()->getTarget_lv2())){
            bool l_ok = false;
            int l_n = l_it.at()->getTarget_lv2()->getField(M1Env::TEI_N_ATTR_SIID).toInt(&l_ok);
            if(l_ok && l_n > l_max) l_max = l_n;
        }
    return l_max + 1;
}

/**
 * @brief Converts a plain-text question into a TEI <div type="question">: one <p> per block of non-empty lines
 * (blank lines separate paragraphs, line breaks within a paragraph become spaces), XML-escaped
 * @param p_question the question as typed
 * @return the <div type="question"> element
 */
QString M1Store::AIChat::questionToTei(const QString& p_question){
    QString l_ret = "<div type=\"question\">\n";
    const QStringList l_paragraphs = p_question.split(QRegularExpression("\\n\\s*\\n"), Qt::SkipEmptyParts);
    for(const QString& l_para : l_paragraphs){
        QString l_text = l_para.simplified();
        if(l_text.length() > 0) l_ret += QString("  <p>%1</p>\n").arg(l_text.toHtmlEscaped());
    }
    l_ret += "</div>";
    return l_ret;
}

/**
 * @brief The TEI elements an answer may contain, with their allowed attributes (the elements the importer understands,
 * minus the header lists, persons, lexicon and figures). Drives both the check (checkAnswerFragment()) and the
 * output rules sent to the chatbot (outputRules())
 * @return element name --> allowed attributes
 */
const QMap<QString, QStringList>& M1Store::AIChat::answerWhitelist(){
    static const QMap<QString, QStringList> ls_whitelist = {
        // blocks
        {"div", {"type", "n"}}, {"head", {"type"}}, {"p", {}}, {"quote", {"type", "rend", "xml:lang"}},
        {"eg", {"xml:space"}}, {"list", {"type"}}, {"item", {}}, {"table", {"rows", "cols"}}, {"row", {"role"}}, {"cell", {}},
        {"lg", {"type"}}, {"l", {"type"}}, {"note", {"type", "place", "n"}}, {"cit", {"type", "xml:lang"}},
        // inline
        {"hi", {"type", "rend", "xml:lang"}}, {"foreign", {"type", "rend", "xml:lang"}}, {"span", {"type", "rend", "xml:lang"}},
        {"formula", {"type", "rend", "xml:lang"}}, {"code", {"type", "rend", "xml:lang"}}, {"q", {"type", "rend", "xml:lang"}},
        {"name", {"type", "n", "rend", "xml:lang"}}, {"term", {"type", "n", "rend", "xml:lang"}},
        {"title", {"type", "n", "rend", "xml:lang", "level"}},
        // bibliography (<bibl> holds the others, which hold plain text only)
        {"bibl", {"type", "xml:lang"}}, {"author", {"type", "xml:lang"}}, {"publisher", {"type", "xml:lang"}},
        {"pubPlace", {"type", "xml:lang"}}, {"date", {"type", "xml:lang", "when"}}, {"citedRange", {"type", "xml:lang", "unit"}},
        {"biblScope", {"type", "xml:lang", "unit"}}, {"ref", {"type", "xml:lang", "target"}}};
    return ls_whitelist;
}

/**
 * @brief Checks an answer fragment before import: well-formed XML, a single top-level <div type="answer">, only
 * whitelisted elements and attributes (see answerWhitelist()), plain text only in the bibliographic leaf elements,
 * no text directly in structural elements, no reserved <div> types inside the answer
 *
 * What is left (keys, structure details) is checked by the importer itself (see appendCycle()).
 * @param p_answer_xml the fragment as returned by the chatbot
 * @param p_errors receives the problems found (appended)
 * @return true if the fragment is acceptable
 */
bool M1Store::AIChat::checkAnswerFragment(const QString& p_answer_xml, QStringList& p_errors){
    static const QStringList l_leaf_tags = {"publisher", "date", "pubPlace", "citedRange", "biblScope", "ref", "author"};
    static const QStringList l_structural_tags = {"div", "list", "table", "row"};
    static const QStringList l_reserved_div_types = {"answer", "question", "cycle", "lexicon", "bibliography", "context"};
    const QMap<QString, QStringList>& l_whitelist = answerWhitelist();

    const int l_errors_before = p_errors.size();
    QXmlStreamReader l_reader(p_answer_xml);
    QStringList l_stack;
    int l_top_elements = 0;
    while(!l_reader.atEnd()){
        QXmlStreamReader::TokenType l_tt = l_reader.readNext();
        const QString l_line = QString("line %1").arg(l_reader.lineNumber());
        if(l_tt == QXmlStreamReader::StartElement){
            const QString l_name = l_reader.qualifiedName().toString();
            const QXmlStreamAttributes l_attr = l_reader.attributes();
            if(l_stack.isEmpty()){
                l_top_elements++;
                if(l_name != "div" || l_attr.value("type") != QString("answer"))
                    p_errors.append(QString("%1: the top-level element must be <div type=\"answer\">, not <%2>").arg(l_line, l_name));
                for(const QXmlStreamAttribute& a : l_attr)
                    if(a.qualifiedName() != QString("type"))
                        p_errors.append(QString("%1: <div type=\"answer\"> takes no other attribute (@%2)").arg(l_line, a.qualifiedName().toString()));
            }
            else if(!l_whitelist.contains(l_name))
                p_errors.append(QString("%1: element <%2> not allowed").arg(l_line, l_name));
            else{
                for(const QXmlStreamAttribute& a : l_attr){
                    const QString l_attr_name = a.qualifiedName().toString();
                    if(l_attr_name == "ref" || l_attr_name == "xml:id")
                        p_errors.append(QString("%1: @%2 not allowed (no lexicon keys may be created or referenced)").arg(l_line, l_attr_name));
                    else if(!l_whitelist[l_name].contains(l_attr_name))
                        p_errors.append(QString("%1: attribute @%2 not allowed on <%3>").arg(l_line, l_attr_name, l_name));
                }
                if(l_name == "div" && l_reserved_div_types.contains(l_attr.value("type").toString()))
                    p_errors.append(QString("%1: <div type=\"%2\"> not allowed inside the answer").arg(l_line, l_attr.value("type").toString()));
                if(l_leaf_tags.contains(l_stack.last()))
                    p_errors.append(QString("%1: <%2> holds plain text only (no <%3> inside)").arg(l_line, l_stack.last(), l_name));
            }
            l_stack.append(l_name);
        }
        else if(l_tt == QXmlStreamReader::EndElement){
            if(!l_stack.isEmpty()) l_stack.removeLast();
        }
        else if(l_tt == QXmlStreamReader::Characters && !l_stack.isEmpty() && l_structural_tags.contains(l_stack.last()) &&
                l_reader.text().toString().trimmed().length() > 0)
            p_errors.append(QString("%1: text directly inside <%2> (put it in a <p>, <item> or <cell>): \"%3\"")
                                .arg(l_line, l_stack.last(), l_reader.text().toString().trimmed().left(40)));
    }
    if(l_reader.hasError())
        p_errors.append(QString("XML error line %1: %2").arg(l_reader.lineNumber()).arg(l_reader.errorString()));
    else if(l_top_elements == 0)
        p_errors.append("no <div type=\"answer\"> element found");
    return p_errors.size() == l_errors_before;
}

/**
 * @brief Adds a cycle (question + answer) at the bottom of the chat log of an ongoing chat, through the TEI importer
 *
 * The cycle <div type="cycle" n="..."> (number from nextCycleNumber()) wraps the question (questionToTei()) and the answer
 * fragment. It is written to a temporary TEI file imported with TEIInterface::appendToText(). On failure, nothing is written
 * to the graph (the shape check and the importer's preScan() run before any write) and p_errors holds the problems found.
 * On success, the raw answer goes to the AICRR field of the chat. Call it inside a Transaction.
 * @param p_chat the chat (must be ongoing)
 * @param p_question the question as typed (plain text)
 * @param p_answer_xml the <div type="answer"> fragment
 * @param p_errors receives the problems found (appended)
 * @return the new cycle <div>, or nullptr on failure
 */
M1Store::Item_lv2* M1Store::AIChat::appendCycle(Item_lv2* p_chat, const QString& p_question, const QString& p_answer_xml, QStringList& p_errors){
    if(state(p_chat) != State::Ongoing){
        p_errors.append(QString("the chat is %1, not ongoing").arg(stateName(state(p_chat))));
        return nullptr;
    }
    Item_lv2* l_log = chatLog(p_chat);
    if(l_log == nullptr){
        p_errors.append("the chat has no chat log text");
        return nullptr;
    }
    if(!checkAnswerFragment(p_answer_xml, p_errors)) return nullptr;

    const int l_n = nextCycleNumber(l_log);
    QTemporaryFile l_file;
    if(!l_file.open()){
        p_errors.append(QString("cannot create a temporary file: %1").arg(l_file.errorString()));
        return nullptr;
    }
    const QString l_tei = QString(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<TEI xmlns=\"http://www.tei-c.org/ns/1.0\">\n"
        "<teiHeader><fileDesc><titleStmt><title>Chat log</title></titleStmt></fileDesc></teiHeader>\n"
        "<text><body>\n"
        "<div type=\"cycle\" n=\"%1\">\n%2\n%3\n</div>\n"
        "</body></text>\n"
        "</TEI>\n").arg(l_n).arg(questionToTei(p_question), p_answer_xml.trimmed());
    l_file.write(l_tei.toUtf8());
    l_file.close();

    try{
        TEIInterface::appendToText(l_file.fileName(), l_log);
    }
    catch(const M1Env::M1Exception& e){
        p_errors.append(TEIInterface::errors());
        if(TEIInterface::errors().isEmpty()) p_errors.append(QString("%1 (error %2)").arg(e.message()).arg(e.code()));
        return nullptr;
    }

    p_chat->setFieldEdge(p_answer_xml, M1Env::AICHAT_RAW_RESPONSE_SIID);
    p_chat->setLMD2Now_lv1();
    for(Item_lv2_iterator l_it = l_log->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) && isCycle(l_it.at()->getTarget_lv2()) &&
           l_it.at()->getTarget_lv2()->getField(M1Env::TEI_N_ATTR_SIID) == QString::number(l_n))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief Tells whether a cycle is one of the example cycles (typed CYCEX)
 * @param p_div the cycle
 * @return true if it is an example cycle
 */
bool M1Store::AIChat::isExampleCycle(const Item_lv2* p_div){
    return p_div != nullptr && p_div->isFullVertex() && p_div->isOfType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
}

/**
 * @brief Adds a cycle to the example cycles (at the end of the list) or removes it from them. Call it inside a Transaction.
 * @param p_div the cycle
 * @param p_example true to add it, false to remove it
 */
void M1Store::AIChat::setExampleCycle(Item_lv2* p_div, const bool p_example){
    if(p_example && !isExampleCycle(p_div)) p_div->setType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
    else if(!p_example && isExampleCycle(p_div)) p_div->unsetType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
}

/**
 * @brief The example cycles, in the order of the live ITO edges of the CYCEX type vertex (the first one is the default)
 * @return the example cycles
 */
QList<M1Store::Item_lv2*> M1Store::AIChat::exampleCycles(){
    QList<Item_lv2*> l_ret;
    Item_lv2* l_type = Item_lv2::getExisting(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
    for(Item_lv2_iterator l_it = l_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/**
 * @brief The example cycle of a chat: the cycle whose ItemID is in its AICEX field, if it still is an example cycle
 * @param p_chat the chat
 * @return the example cycle, or nullptr if none
 */
M1Store::Item_lv2* M1Store::AIChat::exampleCycle(const Item_lv2* p_chat){
    if(!isChat(p_chat)) return nullptr;
    bool l_ok = false;
    const M1Env::ItemID l_id = p_chat->getField(M1Env::AICHAT_EXAMPLE_SIID).toLongLong(&l_ok);
    if(!l_ok) return nullptr;
    for(Item_lv2* l_cycle : exampleCycles())
        if(l_cycle->item_id() == l_id) return l_cycle;
    return nullptr;
}

/**
 * @brief The cycles of a chat log, in conversation order (live OWNS edges, as displayed)
 * @param p_chat_log the chat log text
 * @return the cycles
 */
QList<M1Store::Item_lv2*> M1Store::AIChat::cycles(const Item_lv2* p_chat_log){
    QList<Item_lv2*> l_ret;
    if(p_chat_log == nullptr) return l_ret;
    for(Item_lv2* l_child : TEIExport::children(p_chat_log))
        if(isCycle(l_child)) l_ret.append(l_child);
    return l_ret;
}

/**
 * @brief The question and answer of a cycle, as TEI (see TEIExport::element())
 * @param p_cycle the cycle
 * @param p_question receives the <div type="question"> ("" if none)
 * @param p_answer receives the <div type="answer"> ("" if none)
 */
void M1Store::AIChat::cycleParts(const Item_lv2* p_cycle, QString& p_question, QString& p_answer){
    p_question.clear();
    p_answer.clear();
    for(const Item_lv2* l_child : TEIExport::children(p_cycle)){
        if(!l_child->isOfType(M1Env::TEXT_DIV_SIID)) continue;
        const QString l_type = l_child->getField(M1Env::TEI_TYPE_ATTR_SIID);
        if(l_type == "question" && p_question.isEmpty()) p_question = TEIExport::element(l_child);
        else if(l_type == "answer" && p_answer.isEmpty()) p_answer = TEIExport::element(l_child);
    }
}

/**
 * @brief The output format rules sent to the chatbot after the editable instructions, generated from answerWhitelist()
 * @return the rules
 */
QString M1Store::AIChat::outputRules(){
    QString l_elements;
    const QMap<QString, QStringList>& l_whitelist = answerWhitelist();
    for(auto l_it = l_whitelist.cbegin(); l_it != l_whitelist.cend(); ++l_it){
        QStringList l_attr;
        for(const QString& a : l_it.value()) l_attr.append("@" + a);
        l_elements += QString("  <%1>%2\n").arg(l_it.key(), l_attr.isEmpty() ? QString() : " " + l_attr.join(" "));
    }
    return QString(
        "OUTPUT FORMAT (mandatory)\n"
        "Your reply is imported automatically into a TEI XML database. Reply with exactly one XML element, "
        "<div type=\"answer\">...</div>, and nothing else: no text before or after it, no Markdown, no code fences, "
        "no XML declaration, no namespace declaration. <div type=\"answer\"> takes no other attribute.\n"
        "Inside it, use only the following TEI elements, with only the attributes listed:\n%1"
        "Rules:\n"
        "- Text goes in <p> (or <item>, <cell>, <l>, <head>, <note>), never directly in <div>, <list>, <table> or <row>.\n"
        "- Sections: nested <div> starting with a <head>. Never use the div types answer, question, cycle, lexicon, "
        "bibliography or context inside the answer.\n"
        "- Lists: <list><item>...</item></list>. Tables: <table><row role=\"label\"><cell>...</cell></row>...</table>.\n"
        "- Quotations: <q> inside a paragraph, <quote> as a block; a quotation with its source: <cit><quote>...</quote><bibl>...</bibl></cit>.\n"
        "- Emphasis: <hi rend=\"italic\">, \"bold\", \"underline\", \"sup\" or \"sub\". Words in another language: <foreign xml:lang=\"...\">. "
        "Verse: <lg><l>...</l></lg>. Preformatted text: <eg xml:space=\"preserve\">. Footnotes: <note> inside a paragraph.\n"
        "- People, places, dynasties, organizations, events: <name type=\"person\">, \"place\", \"org\", ...; key concepts: <term>; "
        "titles of works: <title>.\n"
        "- <author>, <publisher>, <pubPlace>, <date>, <citedRange>, <biblScope> belong in a <bibl> and hold plain text only. "
        "Links: <ref target=\"URL\">text</ref>.\n"
        "- Never use @xml:id or @ref.\n"
        "- Escape & and < in text as &amp; and &lt;.\n").arg(l_elements);
}

/**
 * @brief The system part of a request: the editable instructions of the chat (AICSI), the output rules and, if any,
 * the example cycle of the chat. The context documents will be added here (phase 4)
 * @param p_chat the chat
 * @return the system part
 */
QString M1Store::AIChat::systemPrompt(const Item_lv2* p_chat){
    QString l_ret = p_chat->getField(M1Env::AICHAT_INSTRUCTIONS_SIID).trimmed() + "\n\n" + outputRules();
    const Item_lv2* l_example = exampleCycle(p_chat);
    if(l_example != nullptr){
        QString l_question, l_answer;
        cycleParts(l_example, l_question, l_answer);
        if(l_question.length() > 0 && l_answer.length() > 0)
            l_ret += QString("\nEXAMPLE of an exchange: a question as the database sends it, then a well-formed answer\n%1\n%2\n")
                         .arg(l_question, l_answer);
    }
    const QString l_context = context(p_chat);
    if(l_context.length() > 0)
        l_ret += "\nCONTEXT DOCUMENTS (TEI): the material this conversation is about, one <div type=\"context\"> per document\n" + l_context;
    else
        l_ret += "\nCONTEXT DOCUMENTS: none for this conversation.\n";
    return l_ret;
}

/**
 * @brief The whole request of the manual relay, to be pasted into a NEW chatbot conversation: system part,
 * conversation so far (all the cycles of the chat log) and the new question
 * @param p_chat the chat
 * @param p_question the new question (plain text)
 * @return the request
 */
QString M1Store::AIChat::relayRequest(const Item_lv2* p_chat, const QString& p_question){
    QString l_ret = "=== INSTRUCTIONS ===\n" + systemPrompt(p_chat);
    const QList<Item_lv2*> l_cycles = cycles(chatLog(p_chat));
    if(!l_cycles.isEmpty()){
        l_ret += "\n=== CONVERSATION SO FAR (oldest first) ===\n";
        for(const Item_lv2* l_cycle : l_cycles){
            QString l_question, l_answer;
            cycleParts(l_cycle, l_question, l_answer);
            l_ret += l_question + "\n" + l_answer + "\n\n";
        }
    }
    l_ret += "\n=== NEW QUESTION ===\n" + questionToTei(p_question) +
             "\n\nReply with the <div type=\"answer\"> element only.\n";
    return l_ret;
}

/**
 * @brief The repair request sent after an invalid answer: the problems found and the answer itself
 * @param p_answer_xml the invalid answer
 * @param p_errors the problems found
 * @return the request
 */
QString M1Store::AIChat::repairRequest(const QString& p_answer_xml, const QStringList& p_errors){
    return QString("Your previous answer could not be imported, for the following reason(s):\n- %1\n\n"
                   "Here it is again:\n%2\n\n"
                   "Return the corrected answer: one <div type=\"answer\"> element only, following the OUTPUT FORMAT rules, "
                   "with the same content.\n").arg(p_errors.join("\n- "), p_answer_xml);
}

/**
 * @brief Extracts the answer from a reply as pasted or received: from the first <div type="answer" to the last </div>
 * (drops code fences and any text around it)
 * @param p_reply the reply
 * @return the <div type="answer"> fragment, or the trimmed reply if none is found
 */
QString M1Store::AIChat::extractAnswer(const QString& p_reply){
    static const QRegularExpression l_re_start("<div\\s+type\\s*=\\s*[\"']answer[\"']");
    const qsizetype l_start = p_reply.indexOf(l_re_start);
    const qsizetype l_end = p_reply.lastIndexOf("</div>");
    if(l_start < 0 || l_end < l_start) return p_reply.trimmed();
    return p_reply.mid(l_start, l_end + 6 - l_start);
}

/**
 * @brief The elements of the context of a chat: targets of the live OWNS edges of its context folder, in folder order
 * @param p_chat the chat
 * @return the context elements (Works, texts, TEI nodes, previous chats, folders)
 */
QList<M1Store::Item_lv2*> M1Store::AIChat::contextElements(const Item_lv2* p_chat){
    QList<Item_lv2*> l_ret;
    const Item_lv2* l_folder = contextFolder(p_chat);
    if(l_folder == nullptr) return l_ret;
    for(Item_lv2_iterator l_it = l_folder->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/**
 * @brief One context element as TEI (content of its <div type="context">), recursively
 *
 * Work: its texts (one <div type="text"> each, with the text title as <head>). Text: its body. TEI body node: itself.
 * Previous AI chat: the cycles of its chat log only. Other vertex (folder, ...): its OWNS children, recursively.
 * Every item is exported once at most (p_visited), which also stops cycles in the graph.
 * @param p_item the element
 * @param p_indent indentation level
 * @param p_visited items already exported (updated)
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the TEI, "" if nothing to export
 */
QString M1Store::AIChat::contextElementTei(const Item_lv2* p_item, const int p_indent, QSet<unsigned long long>& p_visited, QStringList& p_warnings){
    if(p_item == nullptr || !p_item->isFullVertex() || p_visited.contains(p_item->item_id())) return QString();
    p_visited.insert(p_item->item_id());
    const QString l_indent = QString("  ").repeated(p_indent);

    if(TEIExport::isTeiNode(p_item)) return l_indent + TEIExport::element(p_item, p_indent) + "\n";

    if(p_item->isOfType(M1Env::TEXT_SIID)){
        const QString l_body = TEIExport::textBody(p_item, p_indent + 1);
        if(l_body.isEmpty()) return QString();
        return QString("%1<div type=\"text\">\n%1  <head>%2</head>\n%3%1</div>\n")
            .arg(l_indent, QString(p_item->text()).toHtmlEscaped(), l_body);
    }

    // previous chat: its chat log only (not its own context, settings, ...)
    if(isChat(p_item)){
        QString l_cycles;
        for(const Item_lv2* l_cycle : cycles(chatLog(p_item)))
            l_cycles += l_indent + "  " + TEIExport::element(l_cycle, p_indent + 1) + "\n";
        if(l_cycles.isEmpty()) return QString();
        return QString("%1<div type=\"chat\">\n%1  <head>AI chat: %2</head>\n%3%1</div>\n")
            .arg(l_indent, QString(p_item->text()).toHtmlEscaped(), l_cycles);
    }

    // Work (its texts) or any other vertex (its owned items, recursively)
    const bool l_is_work = p_item->isOfType(M1Env::WORKS_SIID);
    QString l_content;
    for(Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next()){
        if(!l_it.at()->isFullEdge() || l_it.at()->isDead() || !l_it.at()->isOfType(M1Env::OWNS_SIID)) continue;
        const Item_lv2* l_child = l_it.at()->getTarget_lv2();
        if(l_is_work && !l_child->isOfType(M1Env::TEXT_SIID)) continue;   // lexicon folders, ...
        l_content += contextElementTei(l_child, p_indent + 1, p_visited, p_warnings);
    }
    if(l_content.isEmpty()) return QString();
    return QString("%1<div type=\"%2\">\n%1  <head>%3</head>\n%4%1</div>\n")
        .arg(l_indent, l_is_work ? "work" : "folder", QString(p_item->text()).toHtmlEscaped(), l_content);
}

/**
 * @brief Builds the context package of a chat: one TEI document holding one <div type="context" n="..."> per element of
 * its context folder (see contextElementTei()), then a <div type="lexicon"> with the lexicon entries of the elements
 * whose Lexicon box is ticked (see lexiconElements(), collectLexicon(), entryTei())
 * @param p_chat the chat
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the TEI document, "" if the context folder is empty
 */
QString M1Store::AIChat::buildContext(const Item_lv2* p_chat, QStringList& p_warnings){
    QSet<unsigned long long> l_visited;
    l_visited.insert(p_chat->item_id());     // a chat never exports itself
    QString l_divs;
    int l_n = 0;
    // lexicon entries of the ticked elements (see lexiconElements()), in order of first occurrence
    const QSet<unsigned long long> l_lexicon_ids = lexiconElements(p_chat);
    QList<Item_lv2*> l_entries;
    QSet<unsigned long long> l_entry_ids;
    for(const Item_lv2* l_element : contextElements(p_chat)){
        if(l_lexicon_ids.contains(l_element->item_id())){
            QSet<unsigned long long> l_lex_visited;
            collectLexicon(l_element, l_lex_visited, l_entries, l_entry_ids);
        }
        const QString l_tei = contextElementTei(l_element, 3, l_visited, p_warnings);
        if(l_tei.isEmpty()){
            p_warnings.append(QString("context element \"%1\" has nothing to export").arg(l_element->text()));
            continue;
        }
        l_divs += QString("    <div type=\"context\" n=\"%1\">\n%2    </div>\n").arg(++l_n).arg(l_tei);
    }
    if(!l_entries.isEmpty()){
        l_divs += "    <div type=\"lexicon\">\n";
        for(int i = 0; i < l_entries.size(); i++) l_divs += "      " + entryTei(l_entries[i], i + 1) + "\n";
        l_divs += "    </div>\n";
    }
    if(l_divs.isEmpty()) return QString();
    return QString("<TEI xmlns=\"http://www.tei-c.org/ns/1.0\">\n"
                   "<teiHeader><fileDesc><titleStmt><title>Context of the AI chat \"%1\"</title></titleStmt></fileDesc></teiHeader>\n"
                   "<text>\n  <body>\n%2  </body>\n</text>\n</TEI>\n")
        .arg(QString(p_chat->text()).toHtmlEscaped(), l_divs);
}

/**
 * @brief Takes a new snapshot of the context of a chat into its AICCN field (done by startChat(), and on request).
 * Call it inside a Transaction
 * @param p_chat the chat
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the size of the snapshot, in characters
 */
int M1Store::AIChat::refreshContext(Item_lv2* p_chat, QStringList& p_warnings){
    const QString l_context = buildContext(p_chat, p_warnings);
    p_chat->setFieldEdge(l_context, M1Env::AICHAT_CONTEXT_SIID);
    return l_context.length();
}

/**
 * @brief The context sent with the requests of a chat: its snapshot (AICCN) or, if there is none (chats started before
 * snapshots existed, pre-launch chats), the context built now
 * @param p_chat the chat
 * @return the context TEI document, "" if none
 */
QString M1Store::AIChat::context(const Item_lv2* p_chat){
    const QString l_snapshot = p_chat->getField(M1Env::AICHAT_CONTEXT_SIID);
    if(l_snapshot.length() > 0) return l_snapshot;
    QStringList l_warnings;
    return buildContext(p_chat, l_warnings);
}

/**
 * @brief The context elements of a chat whose lexicon entries are exported (Lexicon tick-boxes, AICLX field)
 * @param p_chat the chat
 * @return their ItemIDs
 */
QSet<unsigned long long> M1Store::AIChat::lexiconElements(const Item_lv2* p_chat){
    QSet<unsigned long long> l_ret;
    for(const QString& l_id : p_chat->getField(M1Env::AICHAT_LEXICON_ELEMENTS_SIID).split(' ', Qt::SkipEmptyParts)){
        bool l_ok = false;
        const unsigned long long l_v = l_id.toULongLong(&l_ok);
        if(l_ok) l_ret.insert(l_v);
    }
    return l_ret;
}

/**
 * @brief Ticks or unticks the Lexicon box of a context element. Call it inside a Transaction
 * @param p_chat the chat
 * @param p_element the context element
 * @param p_lexicon true to export its lexicon entries
 */
void M1Store::AIChat::setLexiconElement(Item_lv2* p_chat, const Item_lv2* p_element, const bool p_lexicon){
    QSet<unsigned long long> l_set = lexiconElements(p_chat);
    if(p_lexicon) l_set.insert(p_element->item_id());
    else l_set.remove(p_element->item_id());
    QStringList l_ids;
    for(unsigned long long l_id : std::as_const(l_set)) l_ids.append(QString::number(l_id));
    l_ids.sort();
    p_chat->setFieldEdge(l_ids.join(' '), M1Env::AICHAT_LEXICON_ELEMENTS_SIID);
}

/**
 * @brief Collects the lexicon entries of a context element: those linked (OCCLY) to the <name>/<term> chunks of its tree.
 * Same traversal as contextElementTei() (works: their texts, chats: their chat log, other vertices: their owned items)
 * @param p_item the element (or a node below it)
 * @param p_visited items already traversed (updated)
 * @param p_entries receives the entries, in order of first occurrence, without duplicates
 * @param p_entry_ids ItemIDs of p_entries (updated)
 */
void M1Store::AIChat::collectLexicon(const Item_lv2* p_item, QSet<unsigned long long>& p_visited,
                                     QList<Item_lv2*>& p_entries, QSet<unsigned long long>& p_entry_ids){
    if(p_item == nullptr || !p_item->isFullVertex() || p_visited.contains(p_item->item_id())) return;
    p_visited.insert(p_item->item_id());

    if(p_item->isOfType(M1Env::TEXT_CHUNK_SIID)){
        const QString l_tag = p_item->getField(M1Env::TEI_TAG_NAME_SIID);
        if(l_tag == "name" || l_tag == "term")
            for(Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
                if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::LEXICON_OOCUR_UP_SIID)){
                    Item_lv2* l_entry = l_it.at()->getTarget_lv2();
                    if(!p_entry_ids.contains(l_entry->item_id())){
                        p_entry_ids.insert(l_entry->item_id());
                        p_entries.append(l_entry);
                    }
                }
    }
    QList<Item_lv2*> l_children;
    if(TEIExport::isTeiNode(p_item) || p_item->isOfType(M1Env::TEXT_SIID)) l_children = TEIExport::children(p_item);
    else if(isChat(p_item)) l_children = cycles(chatLog(p_item));
    else{
        const bool l_is_work = p_item->isOfType(M1Env::WORKS_SIID);
        for(Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
               (!l_is_work || l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_SIID)))
                l_children.append(l_it.at()->getTarget_lv2());
    }
    for(const Item_lv2* l_child : l_children) collectLexicon(l_child, p_visited, p_entries, p_entry_ids);
}

/**
 * @brief A lexicon entry as a TEI <entry> (key, category, lemma, senses)
 * @param p_entry the lexicon entry (LEXEY)
 * @param p_n its number in the lexicon <div>
 * @return the <entry>
 */
QString M1Store::AIChat::entryTei(const Item_lv2* p_entry, const int p_n){
    // category: the lexicon folder the entry belongs to
    QString l_category;
    for(Item_lv2_iterator l_it = p_entry->getIteratorTop(); !l_it.beyondEnd() && l_category.isEmpty(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID))
            for(const QString& l_cat : TEIInterface::lexiconCategoryList())
                if(QString(l_it.at()->getTarget_lv2()->text()) == TEIInterface::lexiconFolderLabelOf(l_cat)){
                    l_category = l_cat;
                    break;
                }
    // lemma: the label without its "[category]" prefix
    QString l_lemma = p_entry->text();
    if(l_lemma.startsWith('[')) l_lemma = l_lemma.mid(l_lemma.indexOf(']') + 1).trimmed();
    QString l_senses;
    int l_sense_n = 0;
    for(Item_lv2_iterator l_it = p_entry->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_SENSE_SIID)){
            const Item_lv2* l_sense = l_it.at()->getTarget_lv2();
            QString l_n = l_sense->getField(M1Env::TEI_N_ATTR_SIID);
            ++l_sense_n;
            if(l_n.isEmpty()) l_n = QString::number(l_sense_n);
            l_senses += QString("<sense n=\"%1\"><def>%2</def></sense>").arg(l_n.toHtmlEscaped(), QString(l_sense->text()).toHtmlEscaped());
        }
    return QString("<entry n=\"%1\" xml:id=\"%2\"%3><form type=\"lemma\"><orth>%4</orth></form>%5</entry>")
        .arg(p_n)
        .arg(p_entry->getField(M1Env::TEI_NAME_TERM_KEY_SIID).toHtmlEscaped(),
             l_category.isEmpty() ? QString() : QString(" type=\"%1\"").arg(l_category.toHtmlEscaped()),
             l_lemma.toHtmlEscaped(), l_senses);
}

/**
 * @brief The turns of a Gemini request: the previous cycles (question = user turn, answer = model turn), then the new
 * question as a user turn. The system part is systemPrompt()
 * @param p_chat the chat
 * @param p_question the new question (plain text)
 * @return (role, text) pairs, role = "user" or "model"
 */
QList<QPair<QString, QString>> M1Store::AIChat::requestTurns(const Item_lv2* p_chat, const QString& p_question){
    QList<QPair<QString, QString>> l_ret;
    for(const Item_lv2* l_cycle : cycles(chatLog(p_chat))){
        QString l_question, l_answer;
        cycleParts(l_cycle, l_question, l_answer);
        if(l_question.isEmpty() || l_answer.isEmpty()) continue;
        l_ret.append({"user", l_question});
        l_ret.append({"model", l_answer});
    }
    l_ret.append({"user", questionToTei(p_question)});
    return l_ret;
}

/**
 * @brief Adds the usage of one request to the totals of a chat (AICPT, AICKT, AICOT, AICCO fields). Call it inside a Transaction
 * @param p_chat the chat
 * @param p_prompt prompt tokens (cached ones included)
 * @param p_cached cached prompt tokens
 * @param p_output output tokens (thoughts included)
 * @param p_cost cost estimate, in dollars
 */
void M1Store::AIChat::addUsage(Item_lv2* p_chat, const qint64 p_prompt, const qint64 p_cached, const qint64 p_output, const double p_cost){
    p_chat->setFieldEdge(QString::number(p_chat->getField(M1Env::AICHAT_PROMPT_TOKENS_SIID).toLongLong() + p_prompt), M1Env::AICHAT_PROMPT_TOKENS_SIID);
    p_chat->setFieldEdge(QString::number(p_chat->getField(M1Env::AICHAT_CACHED_TOKENS_SIID).toLongLong() + p_cached), M1Env::AICHAT_CACHED_TOKENS_SIID);
    p_chat->setFieldEdge(QString::number(p_chat->getField(M1Env::AICHAT_OUTPUT_TOKENS_SIID).toLongLong() + p_output), M1Env::AICHAT_OUTPUT_TOKENS_SIID);
    p_chat->setFieldEdge(QString::number(p_chat->getField(M1Env::AICHAT_COST_SIID).toDouble() + p_cost, 'f', 4), M1Env::AICHAT_COST_SIID);
}

/**
 * @brief appendCycle() in its own Transaction, with the partial data of a failed import undone (Archive::rollback(1)).
 * Must be called outside any Transaction
 * @param p_chat the chat (must be ongoing)
 * @param p_question the question (plain text)
 * @param p_answer_xml the <div type="answer"> fragment
 * @param p_errors receives the problems found (appended)
 * @return the new cycle, or nullptr on failure
 */
M1Store::Item_lv2* M1Store::AIChat::importCycle(Item_lv2* p_chat, const QString& p_question, const QString& p_answer_xml, QStringList& p_errors){
    Item_lv2* l_cycle = nullptr;
    const int l_errors_before = p_errors.size();
    const int l_tx_before = Archive::transactionCount();
    try{
        Transaction l_archive_tx(QString("AI chat cycle: %1").arg(p_chat->text()));
        l_cycle = appendCycle(p_chat, p_question, p_answer_xml, p_errors);
    }
    catch(const M1Env::M1Exception& e){
        p_errors.append(QString("%1 (error %2)").arg(e.message()).arg(e.code()));
    }
    catch(const std::exception& e){
        p_errors.append(QString(e.what()));
    }
    if(l_cycle == nullptr){
        // partial data of a failed import (its transaction was committed while the exception unwound)
        if(Archive::transactionCount() > l_tx_before){
            const QString l_rollback_error = Archive::rollback(1);
            if(!l_rollback_error.isEmpty()) p_errors.append(QString("the partial import could not be undone: %1").arg(l_rollback_error));
        }
        if(p_errors.size() == l_errors_before) p_errors.append("the import did not create the cycle (unknown reason)");
    }
    return l_cycle;
}
