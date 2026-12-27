#include "m1C_interp_aichat.h"
#include "m1C_interp_aichat_widgets.h"
#include "m1C_tei_interface.h"
#include "m1C_tei_actions.h"
#include "m1C_interp_files.h"
#include "m1B_lv2_item.h"
#include "m1B_lv2_iterators.h"
#include "m1B_graph_init.h"
#include "m1B_store.h"
#include "m1B_archive.h"
#include "m1A_env.h"
#include "m1D_tree_display.h"

#include <QSettings>
#include <QTemporaryFile>
#include <QXmlStreamReader>
#include <QDateTime>
#include <QRegularExpression>
#include <QLoggingCategory>
#include <QMenu>
#include <QInputDialog>
#include <QMessageBox>
#include <cstdio>

Q_LOGGING_CATEGORY(g_cat_aichat, "interp.aichat")

using M1Store::Item_lv2;
using M1Store::Item_lv2_iterator;
using M1Store::InsertionPoint;

const char* M1MidPlane::AIChatInterp::DEFAULT_MODEL = "gemini-4-carbon";
const char* M1MidPlane::AIChatInterp::DEFAULT_THINKING_LEVEL = "high";
QStringList M1MidPlane::AIChatInterp::cm_models;
bool M1MidPlane::AIChatInterp::cm_models_requested = false;

/** --------------------------------------------------------------- AIChatInterp: statics -----------------------------
 * @brief Default system instructions of a new chat (copied into its AICSI field at creation, then editable)
 *
 * Only the human-editable part: the output format rules (TEI tag whitelist, example cycle) and the context package are
 * added when a request is built.
 * @return the default instructions
 */
const QString& M1MidPlane::AIChatInterp::defaultInstructions(){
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
        "Grounding: where possible, ground your answer in the context and point to the relevant work or section.\n"
        "\n"
        "Names and terms: use <name> and <term> only for the people, places, groups and concepts that have an entry in the "
        "lexicon of the context documents (<div type=\"lexicon\">). Every time you use one, give it the key of that entry "
        "in a @ref attribute: the @xml:id of the <entry>, copied exactly (for example <term ref=\"KEY\">...</term>). "
        "Never use <name> or <term> without such a key, and never make up a key; if the context has no lexicon, do not use "
        "<name> or <term> at all. For words and phrases in other languages, use <foreign xml:lang=\"...\"> instead; "
        "for emphasis, <hi rend=\"...\">.\n"
        "\n"
        "Emphasis: never use Markdown (**bold**, *italic*, __underline__) for emphasis or anything else; it is not "
        "rendered and the answer is rejected. Use <hi rend=\"bold\">...</hi>, <hi rend=\"italic\">...</hi>, etc. instead.\n"
        "\n"
        "Well-formed XML: close every element with the end tag of the same name, in the reverse order of opening "
        "(<p>...<hi>...</hi>...</p>).");
    return ls_instructions;
}

/**
 * @brief Initialization of the AI chat module (called by Interp::init()): context menu actions
 * - "Create New AI Chat" on any vertex outside TEI data (same rule as "Create New Work"), except an AI chat or its
 *   context folder;
 * - "Select as Example Cycle" / "Remove from Example Cycles" on a <div type="cycle">.
 */
void M1MidPlane::AIChatInterp::init(){
    registerContextActions([](QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree){
        Item_lv2* l_target = p_interp->myself();
        if(!l_target->isFullVertex() || TEIActions::isTeiNode(l_target) ||
           isChat(l_target) || l_target->isOfType(M1Env::AICHAT_CONTEXT_FLDR_SIID)) return;
        QObject::connect(p_menu.addAction("Create New AI Chat"), &QAction::triggered, p_tree, [l_target, p_tree](){
            bool l_ok = false;
            const QString l_title = QInputDialog::getText(p_tree, "New AI Chat",
                                                          QString("Title of the new AI chat under \"%1\":").arg(l_target->text()),
                                                          QLineEdit::Normal, QString(), &l_ok).trimmed();
            if(!l_ok || l_title.isEmpty()) return;
            qCDebug(g_cat_aichat) << "New AI chat" << l_title << "under" << l_target->dbgShort();
            {
                M1Store::Transaction l_archive_tx(QString("New AI chat %1").arg(l_title));
                createChat(l_target, l_title);
            }
            p_tree->mainWindow()->refresh();
        });
    });
    registerContextActions([](QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree){
        Item_lv2* l_div = p_interp->myself();
        if(!isCycle(l_div)) return;
        const bool l_example = !isExampleCycle(l_div);
        QObject::connect(p_menu.addAction(l_example ? "Select as Example Cycle" : "Remove from Example Cycles"), &QAction::triggered,
                         p_tree, [l_div, l_example, p_tree](){
            {
                M1Store::Transaction l_archive_tx(QString(l_example ? "Select example cycle %1" : "Remove example cycle %1").arg(l_div->text()));
                setExampleCycle(l_div, l_example);
            }
            // the cycle's Interp class changes (TEI_DivInterp <--> ExampleCycleInterp)
            forget(l_div->item_id());
            p_tree->mainWindow()->refresh();
        });
    });
}

/**
 * @brief An AIChatInterp if the item is an AI chat (see isChat())
 * @param p_myself the item
 * @return the new Interp, or nullptr
 */
M1MidPlane::AIChatInterp* M1MidPlane::AIChatInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    return isChat(p_myself) ? new AIChatInterp(p_myself) : nullptr;
}

/**
 * @brief The (cached) Interp of an AI chat
 * @param p_chat the chat
 * @return its Interp, nullptr if p_chat is not an AI chat
 */
std::shared_ptr<M1MidPlane::AIChatInterp> M1MidPlane::AIChatInterp::of(M1Store::Item_lv2* p_chat){
    if(!isChat(p_chat)) return nullptr;
    return std::dynamic_pointer_cast<AIChatInterp>(getInterp(p_chat));
}

/**
 * @brief Tells whether an item is an AI chat (full vertex typed AICHT)
 * @param p_item the item to test (nullptr allowed)
 * @return true if it is an AI chat
 */
bool M1MidPlane::AIChatInterp::isChat(const Item_lv2* p_item){
    return p_item != nullptr && p_item->isFullVertex() && p_item->isOfType(M1Env::AICHAT_SIID);
}

/**
 * @brief Creates a new AI chat in the pre-launch state
 *
 * The chat (types AICHT + AICPL) is owned by p_parent (unless p_parent is the AICHT type vertex itself, which already
 * lists it through ITO). It owns, below its auto edge, an empty "Context" folder (AICFL) and, at its bottom, an empty
 * chat log text (TEXT_ + AICHL, text --BLNGS--> chat) labelled "<title> — Chat Log". Fields: model (default model of the settings, else DEFAULT_MODEL),
 * thinking level (DEFAULT_THINKING_LEVEL), system instructions (defaultInstructions()) and, if any, the first example
 * cycle (see exampleCycles()). Call it inside a Transaction.
 * @param p_parent the vertex the chat is created under
 * @param p_title the label of the chat
 * @return the new chat
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::createChat(Item_lv2* p_parent, const QString& p_title){
    Item_lv2* l_chat = Item_lv2::getNew(M1Env::FULL_VERTEX, p_title);
    l_chat->setType(M1Env::AICHAT_SIID);
    l_chat->setType(M1Env::AICHAT_PRELAUNCH_SIID);
    if(p_parent != nullptr && p_parent->item_id() != Item_lv2::getExisting(M1Env::AICHAT_SIID)->item_id())
        p_parent->linkTo(l_chat, M1Env::OWNS_SIID, InsertionPoint::at_bottom, InsertionPoint::at_top);

    // chat log: text --BLNGS--> chat, at the bottom of the chat (same placement as a text in its work)
    Item_lv2* l_log = Item_lv2::getNew(M1Env::FULL_VERTEX, p_title + QString::fromUtf8(" — Chat Log"));
    l_log->setType(M1Env::TEXT_SIID);
    l_log->setType(M1Env::AICHAT_LOG_SIID);
    TEIInterface::setNewTextKey(l_log);
    l_log->linkTo(l_chat, M1Env::BLNGS_SIID, InsertionPoint::at_top, InsertionPoint::at_bottom);

    // context folder: descending edge below the auto edge of the chat
    Item_lv2* l_context = Item_lv2::getNew(M1Env::FULL_VERTEX, "Context");
    l_context->setType(M1Env::AICHAT_CONTEXT_FLDR_SIID);
    l_chat->linkTo(l_context, M1Env::OWNS_SIID, InsertionPoint::below_auto, InsertionPoint::at_top);

    l_chat->setFieldEdge(M1Store::GeminiBackend::settings().value("gemini/default_model", DEFAULT_MODEL).toString(), M1Env::AICHAT_MODEL_SIID);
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
M1MidPlane::AIChatInterp::State M1MidPlane::AIChatInterp::stateOf(const Item_lv2* p_chat){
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
QString M1MidPlane::AIChatInterp::stateName(State p_state){
    switch(p_state){
    case State::PreLaunch: return "pre-launch";
    case State::Ongoing:   return "ongoing";
    case State::Closed:    return "closed";
    default:               return "not a chat";
    }
}

/**
 * @brief Closes the ongoing chats started more than 24 hours ago (creation date, reset by startChat()), with a warning on stdout
 *
 * Pre-launch chats never expire. The chats are those listed under the AICHT type vertex (live ITO edges).
 * Opens its own Transaction if (and only if) at least one chat is closed.
 * @return the number of chats closed
 */
int M1MidPlane::AIChatInterp::closeStaleChats(){
    const QDateTime l_limit = QDateTime::currentDateTime().addSecs(-24 * 3600);
    QList<Item_lv2*> l_stale;
    Item_lv2* l_type = Item_lv2::getExisting(M1Env::AICHAT_SIID);
    for(Item_lv2_iterator l_it = l_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            Item_lv2* l_chat = l_it.at()->getTarget_lv2();
            if(stateOf(l_chat) == State::Ongoing && l_chat->creationDate() < l_limit) l_stale.append(l_chat);
        }
    if(l_stale.isEmpty()) return 0;

    M1Store::Transaction l_archive_tx(QString("Auto-close of %1 AI chat(s)").arg(l_stale.size()));
    for(Item_lv2* l_chat : std::as_const(l_stale)){
        printf("WARNING: AI chat \"%s\" started on %s has been closed (more than 24 hours old)\n",
               QString(l_chat->text()).toUtf8().constData(),
               l_chat->creationDate().toString("dd/MM/yyyy hh:mm").toUtf8().constData());
        // no Interp: none exists yet at startup
        l_chat->unsetType(M1Env::AICHAT_ONGOING_SIID);
        l_chat->setType(M1Env::AICHAT_CLOSED_SIID);
        l_chat->setLMD2Now_lv1();
    }
    fflush(stdout);
    return l_stale.size();
}

/**
 * @brief Gets the chat log of a chat: target of its first live OWNS edge leading to a text (TEXT_)
 * @param p_chat the chat
 * @return the chat log text, or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::chatLogOf(const Item_lv2* p_chat){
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
bool M1MidPlane::AIChatInterp::isCycle(const Item_lv2* p_item){
    return p_item != nullptr && p_item->isFullVertex() && p_item->isOfType(M1Env::TEXT_DIV_SIID) &&
           p_item->getField(M1Env::TEI_TYPE_ATTR_SIID) == QString("cycle");
}

/**
 * @brief Number of the next cycle of a chat log: highest numeric @n of the cycles it owns + 1 (1 if none)
 * @param p_chat_log the chat log text
 * @return the next cycle number
 */
int M1MidPlane::AIChatInterp::nextCycleNumber(const Item_lv2* p_chat_log){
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
 * @brief The cycles of a chat log, in conversation order (live OWNS edges, as displayed)
 * @param p_chat_log the chat log text (nullptr: none)
 * @return the cycles
 */
QList<M1Store::Item_lv2*> M1MidPlane::AIChatInterp::cycles(const Item_lv2* p_chat_log){
    QList<Item_lv2*> l_ret;
    if(p_chat_log == nullptr) return l_ret;
    for(const auto& l_child : TEI_Container::teiChildren(p_chat_log))
        if(isCycle(l_child->myself())) l_ret.append(l_child->myself());
    return l_ret;
}

/**
 * @brief The question and answer of a cycle, as TEI (see Interp::getTEIXMLFragment())
 * @param p_cycle the cycle
 * @param p_question receives the <div type="question"> ("" if none)
 * @param p_answer receives the <div type="answer"> ("" if none)
 */
void M1MidPlane::AIChatInterp::cycleParts(const Item_lv2* p_cycle, QString& p_question, QString& p_answer){
    p_question.clear();
    p_answer.clear();
    const TEI_Container::WithoutIds l_without_ids;     // GUIDs are of no use to the chatbot, which must not produce any
    for(const auto& l_child : TEI_Container::teiChildren(p_cycle)){
        if(!l_child->myself()->isOfType(M1Env::TEXT_DIV_SIID)) continue;
        const QString l_type = l_child->myself()->getField(M1Env::TEI_TYPE_ATTR_SIID);
        if(l_type == "question" && p_question.isEmpty()) p_question = l_child->getTEIXMLFragment();
        else if(l_type == "answer" && p_answer.isEmpty()) p_answer = l_child->getTEIXMLFragment();
    }
}

/**
 * @brief Converts a plain-text question into a TEI <div type="question">: one <p> per block of non-empty lines
 * (blank lines separate paragraphs, line breaks within a paragraph become spaces), XML-escaped
 * @param p_question the question as typed
 * @return the <div type="question"> element
 */
QString M1MidPlane::AIChatInterp::questionToTei(const QString& p_question){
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
const QMap<QString, QStringList>& M1MidPlane::AIChatInterp::answerWhitelist(){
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
 * no text directly in structural elements, no reserved <div> types inside the answer, no Markdown bold (**...**, outside <eg>)
 *
 * Keys: @xml:id is never allowed (no key may be created); @ref only on <name> and <term>, holding one of p_keys (the
 * keys of the lexicon of the context, see contextLexicon()), with or without a leading '#'.
 *
 * What is left (structure details) is checked by the importer itself (see appendCycle()).
 * @param p_answer_xml the fragment as returned by the chatbot
 * @param p_errors receives the problems found (appended)
 * @param p_keys the lexicon keys that @ref may hold (none --> no @ref at all)
 * @return true if the fragment is acceptable
 */
bool M1MidPlane::AIChatInterp::checkAnswerFragment(const QString& p_answer_xml, QStringList& p_errors, const QSet<QString>& p_keys){
    static const QStringList l_leaf_tags = {"publisher", "date", "pubPlace", "citedRange", "biblScope", "ref", "author"};
    static const QStringList l_structural_tags = {"div", "list", "table", "row"};
    static const QStringList l_reserved_div_types = {"answer", "question", "cycle", "lexicon", "bibliography", "context"};
    // Markdown bold (**...**), looked for in the text with the tags removed (it may enclose elements) and the
    // preformatted <eg> blocks removed (code may hold **)
    static const QRegularExpression l_re_eg("<eg[\\s>].*?</eg\\s*>", QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression l_re_tag("<[^>]*>");
    static const QRegularExpression l_re_md_bold("\\*\\*[^*\\s][^*]*\\*\\*");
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
                    if(l_attr_name == "xml:id")
                        p_errors.append(QString("%1: @xml:id not allowed (no lexicon key may be created)").arg(l_line));
                    else if(l_attr_name == "ref"){
                        QString l_key = a.value().toString().trimmed();
                        if(l_key.startsWith('#')) l_key.remove(0, 1);
                        if(p_keys.isEmpty())
                            p_errors.append(QString("%1: @ref not allowed (the context has no lexicon)").arg(l_line));
                        else if(l_name != "name" && l_name != "term")
                            p_errors.append(QString("%1: @ref only on <name> and <term>, not on <%2>").arg(l_line, l_name));
                        else if(!p_keys.contains(l_key))
                            p_errors.append(QString("%1: @ref=\"%2\" is not the @xml:id of an <entry> of the context lexicon "
                                                    "(use an existing key exactly as written there, or no @ref)").arg(l_line, a.value().toString()));
                    }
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
    QString l_plain = p_answer_xml;
    l_plain.remove(l_re_eg).remove(l_re_tag);
    QRegularExpressionMatchIterator l_md_it = l_re_md_bold.globalMatch(l_plain);
    while(l_md_it.hasNext())
        p_errors.append(QString("Markdown emphasis \"%1\": use <hi rend=\"bold\">...</hi>, never **...**")
                            .arg(l_md_it.next().captured(0).left(60)));
    if(l_reader.hasError())
        p_errors.append(QString("XML error line %1: %2").arg(l_reader.lineNumber()).arg(l_reader.errorString()));
    else if(l_top_elements == 0)
        p_errors.append("no <div type=\"answer\"> element found");
    return p_errors.size() == l_errors_before;
}

/**
 * @brief The output format rules sent to the chatbot after the editable instructions, generated from answerWhitelist()
 * @param p_with_keys the context has a lexicon: <name> and <term> may refer to its entries (@ref, see checkAnswerFragment())
 * @return the rules
 */
QString M1MidPlane::AIChatInterp::outputRules(const bool p_with_keys){
    QString l_elements;
    const QMap<QString, QStringList>& l_whitelist = answerWhitelist();
    for(auto l_it = l_whitelist.cbegin(); l_it != l_whitelist.cend(); ++l_it){
        QStringList l_attr;
        for(const QString& a : l_it.value()) l_attr.append("@" + a);
        if(p_with_keys && (l_it.key() == "name" || l_it.key() == "term")) l_attr.append("@ref");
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
        "%2"
        "- Escape & and < in text as &amp; and &lt;.\n").arg(l_elements,
            p_with_keys ? QString("- Every <name> and <term> must carry the key of its entry in the lexicon of the CONTEXT DOCUMENTS "
                                  "(<div type=\"lexicon\">): @ref=\"KEY\", KEY being the @xml:id of the <entry>, copied exactly "
                                  "(one key only). Never invent a key. Never use @xml:id.\n")
                        : QString("- Never use @xml:id or @ref.\n"));
}

/**
 * @brief The repair request sent after an invalid answer: the problems found and the answer itself
 * @param p_answer_xml the invalid answer
 * @param p_errors the problems found
 * @return the request
 */
QString M1MidPlane::AIChatInterp::repairRequest(const QString& p_answer_xml, const QStringList& p_errors){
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
QString M1MidPlane::AIChatInterp::extractAnswer(const QString& p_reply){
    static const QRegularExpression l_re_start("<div\\s+type\\s*=\\s*[\"']answer[\"']");
    const qsizetype l_start = p_reply.indexOf(l_re_start);
    const qsizetype l_end = p_reply.lastIndexOf("</div>");
    if(l_start < 0 || l_end < l_start) return p_reply.trimmed();
    return p_reply.mid(l_start, l_end + 6 - l_start);
}

/**
 * @brief Tells whether a cycle is one of the example cycles (typed CYCEX)
 * @param p_div the cycle
 * @return true if it is an example cycle
 */
bool M1MidPlane::AIChatInterp::isExampleCycle(const Item_lv2* p_div){
    return p_div != nullptr && p_div->isFullVertex() && p_div->isOfType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
}

/**
 * @brief Adds a cycle to the example cycles (at the end of the list) or removes it from them. Call it inside a
 * Transaction, then forget() the cycle's Interp (its class changes)
 * @param p_div the cycle
 * @param p_example true to add it, false to remove it
 */
void M1MidPlane::AIChatInterp::setExampleCycle(Item_lv2* p_div, const bool p_example){
    if(p_example && !isExampleCycle(p_div)) p_div->setType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
    else if(!p_example && isExampleCycle(p_div)) p_div->unsetType(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
}

/**
 * @brief The example cycles, in the order of the live ITO edges of the CYCEX type vertex (the first one is the default)
 * @return the example cycles
 */
QList<M1Store::Item_lv2*> M1MidPlane::AIChatInterp::exampleCycles(){
    QList<Item_lv2*> l_ret;
    Item_lv2* l_type = Item_lv2::getExisting(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
    for(Item_lv2_iterator l_it = l_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/** --------------------------------------------------------------- AIChatInterp: instance ----------------------------
 * @brief Constructor
 * @param p_myself the chat
 */
M1MidPlane::AIChatInterp::AIChatInterp(M1Store::Item_lv2* p_myself) : Interp(p_myself){}

/**
 * @brief Destructor: the panel goes with the Interp (it holds a pointer to it)
 */
M1MidPlane::AIChatInterp::~AIChatInterp(){
    if(m_panel != nullptr){
        m_panel->detach();
        m_panel->deleteLater();
    }
}

/**
 * @brief Icon of the state type (pre-launch, ongoing, closed)
 */
QIcon* M1MidPlane::AIChatInterp::vertexIcon(const M1Store::Item_lv2* p_edge){
    switch(state()){
    case State::PreLaunch: return M1Store::StorageStatic::getQIcon(M1Env::AICHAT_PRELAUNCH_SIID);
    case State::Ongoing:   return M1Store::StorageStatic::getQIcon(M1Env::AICHAT_ONGOING_SIID);
    case State::Closed:    return M1Store::StorageStatic::getQIcon(M1Env::AICHAT_CLOSED_SIID);
    default:               return Interp::vertexIcon(p_edge);
    }
}

/**
 * @brief HTML: title, state, settings, usage totals and the latest cycle
 */
QString M1MidPlane::AIChatInterp::getHtmlVirtual(){
    const QList<Item_lv2*> l_cycles = cycles(chatLog());
    QString l_html = QString("<h1>%1</h1>\n<p style=\"text-align: center;\">AI chat (%2) &mdash; %3, thinking %4 &mdash; %5 cycle(s)</p>\n")
                         .arg(QString(m_myself->text()).toHtmlEscaped(), stateName(state()),
                              model().toHtmlEscaped(),
                              m_myself->getField(M1Env::AICHAT_THINKING_SIID).toHtmlEscaped())
                         .arg(l_cycles.size());
    const qint64 l_prompt = m_myself->getField(M1Env::AICHAT_PROMPT_TOKENS_SIID).toLongLong();
    const qint64 l_cached = m_myself->getField(M1Env::AICHAT_CACHED_TOKENS_SIID).toLongLong();
    l_html += QString("<p style=\"font-size: small; color: #555;\">Totals: prompt %1 tokens (%2), output %3 tokens, about $%4</p>\n")
                  .arg(l_prompt)
                  .arg(l_prompt > 0 ? cacheShare(l_prompt, l_cached) : QString("none cached"))
                  .arg(m_myself->getField(M1Env::AICHAT_OUTPUT_TOKENS_SIID).toLongLong())
                  .arg(m_myself->getField(M1Env::AICHAT_COST_SIID).toDouble(), 0, 'f', 3);
    if(!l_cycles.isEmpty()) l_html += "<h2>Latest cycle</h2>\n" + getInterp(l_cycles.last())->baseText();
    return l_html;
}

/**
 * @brief The "AI Chat" panel of this chat (created once, then kept while the Interp lives)
 */
QWidget* M1MidPlane::AIChatInterp::get_edit_widget(){
    if(m_panel == nullptr) m_panel = new AIChatPanel(this);
    else m_panel->rebuild();
    return m_panel;
}

/**
 * @brief Pre-launch --> ongoing. The creation date is reset to now, so that the 24-hour limit (closeStaleChats()) counts
 * from the start of the conversation, and the context snapshot is taken (refreshContext()). Nothing is done if the chat is
 * not in the pre-launch state. Call it inside a Transaction.
 */
void M1MidPlane::AIChatInterp::startChat(){
    if(state() != State::PreLaunch) return;
    m_myself->unsetType(M1Env::AICHAT_PRELAUNCH_SIID);
    m_myself->setType(M1Env::AICHAT_ONGOING_SIID);
    m_myself->setCD2Now_lv1();
    QStringList l_warnings;
    refreshContext(l_warnings);
}

/**
 * @brief Pre-launch or ongoing --> closed (final: a closed chat cannot be reopened). Nothing is done if the chat is
 * already closed. Call it inside a Transaction.
 */
void M1MidPlane::AIChatInterp::closeChat(){
    const State l_state = state();
    if(l_state == State::Closed || l_state == State::NotAChat) return;
    m_myself->unsetType(l_state == State::Ongoing ? M1Env::AICHAT_ONGOING_SIID : M1Env::AICHAT_PRELAUNCH_SIID);
    m_myself->setType(M1Env::AICHAT_CLOSED_SIID);
    m_myself->setLMD2Now_lv1();
    // no more prompts: the draft of the prompt area goes
    setDraft(m_myself, QString());
}

/**
 * @brief The text of the prompt area of a chat (unsent prompt), held by its AICDF field so that it survives anything
 * (refresh, change of selected chat, restart). It is only emptied when the prompt is sent (see AIChatPanel::submitPrompt())
 * and given back if that prompt gets no answer (questionNotAnswered())
 * @param p_chat the chat (AICHT)
 * @return the draft, "" if none
 */
QString M1MidPlane::AIChatInterp::draft(const M1Store::Item_lv2* p_chat){
    if(p_chat == nullptr) return QString();
    return p_chat->getField(M1Env::AICHAT_DRAFT_SIID);
}

/**
 * @brief Stores the text of the prompt area of a chat in its AICDF field ("" --> the field is unlinked), in a transaction of
 * its own (merged into the caller's if there is one). Nothing is written if the text is unchanged
 * @param p_chat the chat (AICHT)
 * @param p_text the text
 */
void M1MidPlane::AIChatInterp::setDraft(M1Store::Item_lv2* p_chat, const QString& p_text){
    if(p_chat == nullptr || draft(p_chat) == p_text) return;
    M1Store::Transaction l_archive_tx(QString("AI chat prompt draft: %1").arg(p_chat->text()));
    if(p_text.isEmpty()){
        // field edges are only unlinked, never deleted (recycled by the GC)
        if(M1Store::Item_lv2* l_field = p_chat->getFieldEdge(M1Env::AICHAT_DRAFT_SIID)) l_field->unlinkEdge();
    }
    else p_chat->setFieldEdge(p_text, M1Env::AICHAT_DRAFT_SIID);
}

/**
 * @brief The question sent got no answer (request failed or cancelled, answer discarded): it is given back to the prompt
 * area, unless something new has been typed there meanwhile
 */
void M1MidPlane::AIChatInterp::questionNotAnswered(){
    if(m_question.isEmpty() || !draft(m_myself).trimmed().isEmpty()) return;
    setDraft(m_myself, m_question);
    emit draftChanged();
}

/**
 * @brief The model of the chat: its AICMD field, or the default model of the settings file if it has none (or still
 * holds the pseudo-model of the manual relay of the first versions, now removed)
 * @return the model name
 */
QString M1MidPlane::AIChatInterp::model() const{
    const QString l_model = m_myself->getField(M1Env::AICHAT_MODEL_SIID).trimmed();
    if(l_model.isEmpty() || l_model == "Manual relay (clipboard)")
        return M1Store::GeminiBackend::settings().value("gemini/default_model").toString();
    return l_model;
}

/**
 * @brief Gets the context folder of the chat: target of its first live OWNS edge leading to an AICFL vertex
 * @return the context folder, or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::contextFolder() const{
    for(Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::AICHAT_CONTEXT_FLDR_SIID))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief The Interp of the context folder of the chat
 * @return the Interp, nullptr if the chat has no context folder
 */
std::shared_ptr<M1MidPlane::AIChatContextFolderInterp> M1MidPlane::AIChatInterp::contextFolderInterp() const{
    Item_lv2* l_folder = contextFolder();
    if(l_folder == nullptr) return nullptr;
    return std::dynamic_pointer_cast<AIChatContextFolderInterp>(getInterp(l_folder));
}

/**
 * @brief The example cycle of the chat: the cycle whose ItemID is in its AICEX field, if it still is an example cycle
 * @return the example cycle, or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::exampleCycle() const{
    bool l_ok = false;
    const M1Env::ItemID l_id = m_myself->getField(M1Env::AICHAT_EXAMPLE_SIID).toLongLong(&l_ok);
    if(!l_ok) return nullptr;
    for(Item_lv2* l_cycle : exampleCycles())
        if(l_cycle->item_id() == l_id) return l_cycle;
    return nullptr;
}

/**
 * @brief Adds a cycle (question + answer) at the bottom of the chat log of an ongoing chat, through the TEI importer
 *
 * The cycle <div type="cycle" n="..."> (number from nextCycleNumber()) wraps the question (questionToTei()) and the answer
 * fragment. It is written to a temporary TEI file imported with TEIInterface::appendToText(). On failure, nothing is
 * written to the graph (the shape check and the importer's preScan() run before any write) and p_errors holds the problems
 * found. On success, the raw answer goes to the AICRR field of the chat. Call it inside a Transaction.
 * @param p_question the question as typed (plain text)
 * @param p_answer_xml the <div type="answer"> fragment
 * @param p_errors receives the problems found (appended)
 * @return the new cycle <div>, or nullptr on failure
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::appendCycle(const QString& p_question, const QString& p_answer_xml, QStringList& p_errors){
    if(state() != State::Ongoing){
        p_errors.append(QString("the chat is %1, not ongoing").arg(stateName(state())));
        return nullptr;
    }
    Item_lv2* l_log = chatLog();
    if(l_log == nullptr){
        p_errors.append("the chat has no chat log text");
        return nullptr;
    }
    const QMap<QString, Item_lv2*> l_known_entries = contextLexicon();
    const QList<QString> l_key_list = l_known_entries.keys();
    if(!checkAnswerFragment(p_answer_xml, p_errors, QSet<QString>(l_key_list.cbegin(), l_key_list.cend()))) return nullptr;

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
        TEIInterface::appendToText(l_file.fileName(), l_log, l_known_entries);
    }
    catch(const M1Env::M1Exception& e){
        p_errors.append(TEIInterface::errors());
        if(TEIInterface::errors().isEmpty()) p_errors.append(QString("%1 (error %2)").arg(e.message()).arg(e.code()));
        return nullptr;
    }

    m_myself->setFieldEdge(p_answer_xml, M1Env::AICHAT_RAW_RESPONSE_SIID);
    m_myself->setLMD2Now_lv1();
    for(Item_lv2_iterator l_it = l_log->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) && isCycle(l_it.at()->getTarget_lv2()) &&
           l_it.at()->getTarget_lv2()->getField(M1Env::TEI_N_ATTR_SIID) == QString::number(l_n))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief appendCycle() in its own Transaction, with the partial data of a failed import undone (Archive::rollback(1)).
 * Must be called outside any Transaction
 * @param p_question the question (plain text)
 * @param p_answer_xml the <div type="answer"> fragment
 * @param p_errors receives the problems found (appended)
 * @return the new cycle, or nullptr on failure
 */
M1Store::Item_lv2* M1MidPlane::AIChatInterp::importCycle(const QString& p_question, const QString& p_answer_xml, QStringList& p_errors){
    Item_lv2* l_cycle = nullptr;
    const int l_errors_before = p_errors.size();
    const int l_tx_before = M1Store::Archive::transactionCount();
    try{
        M1Store::Transaction l_archive_tx(QString("AI chat cycle: %1").arg(m_myself->text()));
        l_cycle = appendCycle(p_question, p_answer_xml, p_errors);
    }
    catch(const M1Env::M1Exception& e){
        p_errors.append(QString("%1 (error %2)").arg(e.message()).arg(e.code()));
    }
    catch(const std::exception& e){
        p_errors.append(QString(e.what()));
    }
    if(l_cycle == nullptr){
        // partial data of a failed import (its transaction was committed while the exception unwound)
        if(M1Store::Archive::transactionCount() > l_tx_before){
            const QString l_rollback_error = M1Store::Archive::rollback(1);
            if(!l_rollback_error.isEmpty()) p_errors.append(QString("the partial import could not be undone: %1").arg(l_rollback_error));
        }
        if(p_errors.size() == l_errors_before) p_errors.append("the import did not create the cycle (unknown reason)");
    }
    return l_cycle;
}

/**
 * @brief The system part of a request: the editable instructions of the chat (AICSI), the output rules, the example cycle
 * of the chat (if any) and the context documents (see context())
 * @return the system part
 */
QString M1MidPlane::AIChatInterp::systemPrompt(){
    const QString l_context = context();
    QString l_ret = m_myself->getField(M1Env::AICHAT_INSTRUCTIONS_SIID).trimmed() + "\n\n" + outputRules(!lexiconKeys(l_context).isEmpty());
    const Item_lv2* l_example = exampleCycle();
    if(l_example != nullptr){
        QString l_question, l_answer;
        cycleParts(l_example, l_question, l_answer);
        if(l_question.length() > 0 && l_answer.length() > 0)
            l_ret += QString("\nEXAMPLE of an exchange: a question as the database sends it, then a well-formed answer\n%1\n%2\n")
                         .arg(l_question, l_answer);
    }
    if(l_context.length() > 0)
        l_ret += "\nCONTEXT DOCUMENTS (TEI): the material this conversation is about, one <div type=\"context\"> per document\n" + l_context;
    else
        l_ret += "\nCONTEXT DOCUMENTS: none for this conversation.\n";
    return l_ret;
}

/**
 * @brief The turns of a Gemini request: the previous cycles (question = user turn, answer = model turn), then the new
 * question as a user turn. The system part is systemPrompt()
 * @param p_question the new question (plain text)
 * @return (role, text) pairs, role = "user" or "model"
 */
QList<QPair<QString, QString>> M1MidPlane::AIChatInterp::requestTurns(const QString& p_question) const{
    QList<QPair<QString, QString>> l_ret;
    for(const Item_lv2* l_cycle : cycles(chatLog())){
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
 * @brief Adds the usage of one request to the totals of the chat (AICPT, AICKT, AICOT, AICCO fields). Call it inside a Transaction
 * @param p_prompt prompt tokens (cached ones included)
 * @param p_cached cached prompt tokens
 * @param p_output output tokens (thoughts included)
 * @param p_cost cost estimate, in dollars
 */
void M1MidPlane::AIChatInterp::addUsage(const qint64 p_prompt, const qint64 p_cached, const qint64 p_output, const double p_cost){
    m_myself->setFieldEdge(QString::number(m_myself->getField(M1Env::AICHAT_PROMPT_TOKENS_SIID).toLongLong() + p_prompt), M1Env::AICHAT_PROMPT_TOKENS_SIID);
    m_myself->setFieldEdge(QString::number(m_myself->getField(M1Env::AICHAT_CACHED_TOKENS_SIID).toLongLong() + p_cached), M1Env::AICHAT_CACHED_TOKENS_SIID);
    m_myself->setFieldEdge(QString::number(m_myself->getField(M1Env::AICHAT_OUTPUT_TOKENS_SIID).toLongLong() + p_output), M1Env::AICHAT_OUTPUT_TOKENS_SIID);
    m_myself->setFieldEdge(QString::number(m_myself->getField(M1Env::AICHAT_COST_SIID).toDouble() + p_cost, 'f', 4), M1Env::AICHAT_COST_SIID);
}

/**
 * @brief Counts the prompt tokens of the next request of the chat, its question aside: system part (instructions, rules,
 * example, context) and the cycles so far (API countTokens, free). Result through tokensCounted()
 */
void M1MidPlane::AIChatInterp::countTokens(){
    backend()->countTokens(model(), systemPrompt(), requestTurns(QString()));
}

/**
 * @brief Describes a token count from countTokens(): the cost of that prompt for the first request, and for the next
 * ones when the implicit cache applies (prices of the model of the chat, see GeminiBackend::prices())
 * @param p_tokens the prompt tokens
 * @return the description (HTML)
 */
QString M1MidPlane::AIChatInterp::tokenCountText(const qint64 p_tokens) const{
    const QString l_model = model();
    M1Store::GeminiBackend::Usage l_full;
    l_full.m_prompt = p_tokens;
    M1Store::GeminiBackend::Usage l_cached = l_full;
    l_cached.m_cached = p_tokens;
    QString l_ret = QString("Prompt so far (question aside): <b>%1 tokens</b>. Its cost: about $%2 when sent in full, "
                            "about $%3 when it comes from the implicit cache (any request but the first, if they are close enough in time).")
                        .arg(p_tokens)
                        .arg(M1Store::GeminiBackend::cost(l_model, l_full), 0, 'f', 4)
                        .arg(M1Store::GeminiBackend::cost(l_model, l_cached), 0, 'f', 4);
    if(p_tokens < M1Store::GeminiBackend::MIN_CACHED_TOKENS)
        l_ret += QString(" Below %1 tokens, there is no implicit cache.").arg(M1Store::GeminiBackend::MIN_CACHED_TOKENS);
    const M1Store::GeminiBackend::Prices l_prices = M1Store::GeminiBackend::prices(l_model);
    if(p_tokens > M1Store::GeminiBackend::LONG_PROMPT_TOKENS && l_prices.m_input_long >= 0)
        l_ret += QString(" Above %1 tokens, the long-context prices apply.").arg(M1Store::GeminiBackend::LONG_PROMPT_TOKENS);
    return l_ret;
}

/**
 * @brief The share of a prompt taken from the implicit cache, as text
 * @param p_prompt prompt tokens (cached ones included)
 * @param p_cached cached prompt tokens
 * @return e.g. "92% from cache", "" if p_prompt is 0
 */
QString M1MidPlane::AIChatInterp::cacheShare(const qint64 p_prompt, const qint64 p_cached){
    if(p_prompt <= 0) return QString();
    return QString("%1% from cache").arg(qRound(100.0 * double(p_cached) / double(p_prompt)));
}

/**
 * @brief The keys of the lexicon of a context document: @xml:id of the <entry> elements of its <div type="lexicon">
 * (see AIChatContextFolderInterp::buildContext())
 * @param p_context the context TEI document
 * @return the keys, in document order (a key exported twice --> listed twice)
 */
QStringList M1MidPlane::AIChatInterp::lexiconKeys(const QString& p_context){
    static const QRegularExpression l_re("<entry n=\"\\d+\" xml:id=\"([^\"]*)\"");
    QStringList l_ret;
    QRegularExpressionMatchIterator l_it = l_re.globalMatch(p_context);
    while(l_it.hasNext()){
        QString l_key = l_it.next().captured(1);
        l_key.replace("&quot;", "\"").replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
        l_ret.append(l_key);
    }
    return l_ret;
}

/**
 * @brief The lexicon entries the answers may refer to (@ref of <name>/<term>): those of the lexicon of the context
 * (see context(), lexiconKeys()), found again through the context folder (AIChatContextFolderInterp::lexiconEntries()).
 * A key that is not unique (same key in several works) is left out, so that a reference is never ambiguous
 * @return key --> lexicon entry
 */
QMap<QString, M1Store::Item_lv2*> M1MidPlane::AIChatInterp::contextLexicon(){
    QMap<QString, Item_lv2*> l_ret;
    const QStringList l_keys = lexiconKeys(context());
    std::shared_ptr<AIChatContextFolderInterp> l_folder = contextFolderInterp();
    if(l_keys.isEmpty() || l_folder == nullptr) return l_ret;
    QSet<QString> l_ambiguous;
    for(const QString& l_key : l_keys) if(l_keys.count(l_key) > 1) l_ambiguous.insert(l_key);
    const QSet<QString> l_wanted(l_keys.cbegin(), l_keys.cend());
    for(Item_lv2* l_entry : l_folder->lexiconEntries()){
        const QString l_key = l_entry->getField(M1Env::TEI_NAME_TERM_KEY_SIID);
        if(!l_wanted.contains(l_key) || l_ambiguous.contains(l_key)) continue;
        if(l_ret.contains(l_key)) l_ambiguous.insert(l_key);
        else l_ret.insert(l_key, l_entry);
    }
    for(const QString& l_key : std::as_const(l_ambiguous)) l_ret.remove(l_key);
    return l_ret;
}

/**
 * @brief Takes a new snapshot of the context of the chat into its AICCN field (done by startChat(), and on request).
 * Call it inside a Transaction
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the size of the snapshot, in characters
 */
int M1MidPlane::AIChatInterp::refreshContext(QStringList& p_warnings){
    std::shared_ptr<AIChatContextFolderInterp> l_folder = contextFolderInterp();
    const QString l_context = l_folder == nullptr ? QString() : l_folder->buildContext(p_warnings);
    m_myself->setFieldEdge(l_context, M1Env::AICHAT_CONTEXT_SIID);
    return l_context.length();
}

/**
 * @brief The context sent with the requests of the chat: its snapshot (AICCN) or, if there is none (pre-launch chats,
 * chats started before snapshots existed), the context built now
 * @return the context TEI document, "" if none
 */
QString M1MidPlane::AIChatInterp::context(){
    const QString l_snapshot = m_myself->getField(M1Env::AICHAT_CONTEXT_SIID);
    if(l_snapshot.length() > 0) return l_snapshot;
    std::shared_ptr<AIChatContextFolderInterp> l_folder = contextFolderInterp();
    if(l_folder == nullptr) return QString();
    QStringList l_warnings;
    return l_folder->buildContext(l_warnings);
}

/**
 * @brief The Gemini backend of this chat (created on first use, then kept)
 */
M1Store::GeminiBackend* M1MidPlane::AIChatInterp::backend(){
    if(m_backend == nullptr){
        m_backend = new M1Store::GeminiBackend(this);
        connect(m_backend, &M1Store::GeminiBackend::modelsListed, this, [this](const QStringList& p_models){
            cm_models = p_models;
            std::sort(cm_models.begin(), cm_models.end());
            emit modelsChanged();
        });
        connect(m_backend, &M1Store::GeminiBackend::progress, this, [this](int p_chars, qint64 p_tokens){
            emit statusChanged(QString("Receiving: %1 characters, %2 tokens (thinking included)").arg(p_chars).arg(p_tokens));
        });
        connect(m_backend, &M1Store::GeminiBackend::finished, this, &AIChatInterp::onFinished);
        connect(m_backend, &M1Store::GeminiBackend::tokensCounted, this, &AIChatInterp::tokensCounted);
        connect(m_backend, &M1Store::GeminiBackend::failed, this, &AIChatInterp::onFailed);
    }
    return m_backend;
}

/**
 * @brief Asks the API for the model list, once per session (see models(), modelsChanged())
 */
void M1MidPlane::AIChatInterp::requestModels(){
    if(cm_models_requested) return;
    cm_models_requested = true;
    backend()->listModels();
}

/// parent of the pop-ups of the request flow: the panel (nullptr if none)
QWidget* M1MidPlane::AIChatInterp::dialogParent() const{
    return m_panel;
}

/// busy state changes (see isBusy(), keepInCache())
void M1MidPlane::AIChatInterp::setBusy(bool p_busy){
    if(p_busy == m_busy) return;
    m_busy = p_busy;
    emit busyChanged(p_busy);
}

/**
 * @brief Sends a new question to the chatbot (Gemini): the answer arrives through onFinished() / onFailed()
 * @param p_question the question (plain text)
 */
void M1MidPlane::AIChatInterp::submit(const QString& p_question){
    if(isBusy() || state() != State::Ongoing) return;
    m_question = p_question;
    m_repair_sent = false;
    m_manual_retry = false;
    send(requestTurns(m_question));
}

/**
 * @brief Sends a request (system part from the chat, given turns)
 * @param p_turns the conversation turns
 */
void M1MidPlane::AIChatInterp::send(const QList<QPair<QString, QString>>& p_turns){
    // busy first: generate() may fail at once (no API key, ...), failed() then ends the busy state
    setBusy(true);
    emit statusChanged(m_repair_sent ? "Invalid answer: repair request sent, waiting..." : "Request sent, waiting...");
    emit waitingChanged(true);
    backend()->generate(model(), m_myself->getField(M1Env::AICHAT_THINKING_SIID),
                        systemPrompt(), p_turns);
}

/// cancels the request in progress (onFailed("cancelled") follows)
void M1MidPlane::AIChatInterp::cancel(){
    if(m_backend != nullptr) m_backend->cancel();
}

/**
 * @brief Imports an answer for the current question
 * @param p_answer the answer
 * @param p_errors receives the problems found
 * @return true if the cycle was imported
 */
bool M1MidPlane::AIChatInterp::tryImport(const QString& p_answer, QStringList& p_errors){
    if(importCycle(m_question, p_answer, p_errors) == nullptr) return false;
    emit statusChanged("Answer imported.");
    emit cycleImported();
    return true;
}

/**
 * @brief Complete answer: usage recorded, then import (automatic repair request the first time it fails, then manual
 * handling, see AIChatDialogs::manualHandling()). After a manual retry, the answer must be accepted before it is imported
 * @param p_text the reply
 * @param p_usage its usage
 */
void M1MidPlane::AIChatInterp::onFinished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage){
    emit waitingChanged(false);
    m_last_usage = p_usage;
    {
        M1Store::Transaction l_archive_tx(QString("AI chat usage: %1").arg(m_myself->text()));
        addUsage(p_usage.m_prompt, p_usage.m_cached, p_usage.m_output + p_usage.m_thoughts, M1Store::GeminiBackend::cost(model(), p_usage));
    }
    emit usageChanged();

    const QString l_answer = extractAnswer(p_text);
    if(m_manual_retry && !AIChatDialogs::confirmImport(dialogParent(), l_answer)){
        setBusy(false);
        emit statusChanged("Answer discarded.");
        questionNotAnswered();
        return;
    }
    QStringList l_errors;
    if(tryImport(l_answer, l_errors)){
        setBusy(false);
        return;
    }
    if(!m_repair_sent){
        m_repair_sent = true;
        QList<QPair<QString, QString>> l_turns = requestTurns(m_question);
        l_turns.append({"model", p_text});
        l_turns.append({"user", repairRequest(l_answer, l_errors)});
        send(l_turns);
        return;
    }
    setBusy(false);
    const AIChatDialogs::ManualChoice l_choice = AIChatDialogs::manualHandling(dialogParent(), l_answer, l_errors,
        [this](const QString& p_corrected, QStringList& p_new_errors){return tryImport(extractAnswer(p_corrected), p_new_errors);});
    if(l_choice == AIChatDialogs::ManualChoice::Retry){
        m_repair_sent = false;
        m_manual_retry = true;
        send(requestTurns(m_question));
    }
    else if(l_choice == AIChatDialogs::ManualChoice::Discard){
        emit statusChanged("Answer discarded.");
        questionNotAnswered();
    }
}

/**
 * @brief Request failed or cancelled
 * @param p_error the reason ("cancelled" if cancelled)
 */
void M1MidPlane::AIChatInterp::onFailed(const QString& p_error){
    emit waitingChanged(false);
    setBusy(false);
    emit statusChanged(QString("Request failed: %1").arg(p_error));
    questionNotAnswered();
    if(p_error != "cancelled") QMessageBox::warning(dialogParent(), "AI Chat", QString("The request failed:\n%1").arg(p_error));
}

/** --------------------------------------------------------------- AIChatContextFolderInterp -------------------------
 * @brief An AIChatContextFolderInterp if the item is an AI chat context folder (AICFL)
 * @param p_myself the item
 * @return the new Interp, or nullptr
 */
M1MidPlane::AIChatContextFolderInterp* M1MidPlane::AIChatContextFolderInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::AICHAT_CONTEXT_FLDR_SIID)) return new AIChatContextFolderInterp(p_myself);
    return nullptr;
}

/**
 * @brief Constructor
 * @param p_myself the context folder
 */
M1MidPlane::AIChatContextFolderInterp::AIChatContextFolderInterp(M1Store::Item_lv2* p_myself) : Interp(p_myself){}

/**
 * @brief Destructor: the edit widget goes with the Interp
 */
M1MidPlane::AIChatContextFolderInterp::~AIChatContextFolderInterp(){
    if(m_widget != nullptr) m_widget->deleteLater();
}

/**
 * @brief The chat this folder is the context of: the AI chat at the other end of one of its live full edges
 * @return the chat, or nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::AIChatContextFolderInterp::chat() const{
    for(Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && !l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           AIChatInterp::isChat(l_it.at()->getTarget_lv2()))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief HTML: the context as it is sent (snapshot of an ongoing chat) or would be sent (built now), in a <pre>, cut after
 * 500 000 characters (the HTML view cannot take much more)
 */
QString M1MidPlane::AIChatContextFolderInterp::getHtmlVirtual(){
    static const int MAX_DISPLAY = 500000;
    std::shared_ptr<AIChatInterp> l_chat = AIChatInterp::of(chat());
    QString l_html = QString("<h1>%1</h1>\n").arg(QString(m_myself->text()).toHtmlEscaped());
    if(l_chat == nullptr) return l_html + "<p><i>This context folder belongs to no AI chat.</i></p>\n";
    const bool l_snapshot = l_chat->myself()->getField(M1Env::AICHAT_CONTEXT_SIID).length() > 0;
    const QString l_context = l_chat->context();
    l_html += QString("<p style=\"text-align: center;\">Context of the AI chat \"%1\" &mdash; %2 &mdash; %3 characters (about %4 tokens)</p>\n")
                  .arg(QString(l_chat->myself()->text()).toHtmlEscaped(), l_snapshot ? "snapshot sent with the requests" : "as it would be sent now")
                  .arg(l_context.length()).arg(l_context.length() / 4);
    if(l_context.isEmpty()) return l_html + "<p><i>Empty: no context documents.</i></p>\n";
    l_html += QString("<pre style=\"white-space: pre-wrap; font-size: small;\">%1</pre>\n").arg(l_context.left(MAX_DISPLAY).toHtmlEscaped());
    if(l_context.length() > MAX_DISPLAY) l_html += QString("<p><i>... (%1 more characters)</i></p>\n").arg(l_context.length() - MAX_DISPLAY);
    return l_html;
}

/**
 * @brief The context elements with their Lexicon tick-boxes (created once, then kept while the Interp lives)
 */
QWidget* M1MidPlane::AIChatContextFolderInterp::get_edit_widget(){
    if(m_widget == nullptr) m_widget = new AIChatContextWidget(this);
    else m_widget->reload();
    return m_widget;
}

/**
 * @brief The elements of the context: targets of the live OWNS edges of the folder, in folder order
 * @return the context elements (Works, texts, TEI nodes, previous chats, folders)
 */
QList<M1Store::Item_lv2*> M1MidPlane::AIChatContextFolderInterp::contextElements() const{
    QList<Item_lv2*> l_ret;
    for(Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/**
 * @brief The context elements whose lexicon entries are exported (Lexicon tick-boxes, AICLX field of the chat)
 * @return their ItemIDs
 */
QSet<unsigned long long> M1MidPlane::AIChatContextFolderInterp::lexiconElements() const{
    QSet<unsigned long long> l_ret;
    const Item_lv2* l_chat = chat();
    if(l_chat == nullptr) return l_ret;
    for(const QString& l_id : l_chat->getField(M1Env::AICHAT_LEXICON_ELEMENTS_SIID).split(' ', Qt::SkipEmptyParts)){
        bool l_ok = false;
        const unsigned long long l_v = l_id.toULongLong(&l_ok);
        if(l_ok) l_ret.insert(l_v);
    }
    return l_ret;
}

/**
 * @brief Ticks or unticks the Lexicon box of a context element (AICLX field of the chat). Call it inside a Transaction
 * @param p_element the context element
 * @param p_lexicon true to export its lexicon entries
 */
void M1MidPlane::AIChatContextFolderInterp::setLexiconElement(const Item_lv2* p_element, const bool p_lexicon){
    Item_lv2* l_chat = chat();
    if(l_chat == nullptr) return;
    QSet<unsigned long long> l_set = lexiconElements();
    if(p_lexicon) l_set.insert(p_element->item_id());
    else l_set.remove(p_element->item_id());
    QStringList l_ids;
    for(unsigned long long l_id : std::as_const(l_set)) l_ids.append(QString::number(l_id));
    l_ids.sort();
    l_chat->setFieldEdge(l_ids.join(' '), M1Env::AICHAT_LEXICON_ELEMENTS_SIID);
}

/**
 * @brief One context element as TEI (content of its <div type="context">), recursively
 *
 * Work: its texts (one <div type="text"> each, with the text title as <head>). Text: its body. TEI body node: itself.
 * Previous AI chat: the cycles of its chat log only. Text file pointer (FSFIL): the content of the file, verbatim, in a
 * <div type="file"> (see FileInterp::textContent(); non-text files are skipped with a warning). Other vertex (folder, ...):
 * its OWNS children, recursively.
 * Every item is exported once at most (p_visited), which also stops cycles in the graph.
 * @param p_item the element
 * @param p_indent indentation level
 * @param p_visited items already exported (updated)
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the TEI, "" if nothing to export
 */
QString M1MidPlane::AIChatContextFolderInterp::contextElementTei(Item_lv2* p_item, const int p_indent, QSet<unsigned long long>& p_visited,
                                                               QStringList& p_warnings){
    if(p_item == nullptr || !p_item->isFullVertex() || p_visited.contains(p_item->item_id())) return QString();
    p_visited.insert(p_item->item_id());
    const QString l_indent = QString("  ").repeated(p_indent);

    const std::shared_ptr<Interp> l_interp = getInterp(p_item);
    if(std::dynamic_pointer_cast<TEI_Container>(l_interp) != nullptr) return l_indent + l_interp->getTEIXMLFragment(p_indent) + "\n";

    if(p_item->isOfType(M1Env::TEXT_SIID)){
        const QString l_body = l_interp->getTEIXMLFragment(p_indent + 1);
        if(l_body.isEmpty()) return QString();
        return QString("%1<div type=\"text\">\n%1  <head>%2</head>\n%3%1</div>\n")
            .arg(l_indent, QString(p_item->text()).toHtmlEscaped(), l_body);
    }

    // previous chat: its chat log only (not its own context, settings, ...)
    if(AIChatInterp::isChat(p_item)){
        QString l_cycles;
        for(Item_lv2* l_cycle : AIChatInterp::cycles(AIChatInterp::chatLogOf(p_item)))
            l_cycles += l_indent + "  " + getInterp(l_cycle)->getTEIXMLFragment(p_indent + 1) + "\n";
        if(l_cycles.isEmpty()) return QString();
        return QString("%1<div type=\"chat\">\n%1  <head>AI chat: %2</head>\n%3%1</div>\n")
            .arg(l_indent, QString(p_item->text()).toHtmlEscaped(), l_cycles);
    }

    // file pointer: the content of the file, read now (CDATA, so that the file reads exactly as it is)
    if(FileInterp::isFile(p_item)){
        QString l_text, l_error;
        if(!FileInterp::textContent(FileInterp::filePath(p_item), l_text, l_error)){
            p_warnings.append(QString("file \"%1\" not sent: %2").arg(p_item->text(), l_error));
            return QString();
        }
        l_text.replace("]]>", "]]]]><![CDATA[>");     // a CDATA section cannot contain its own end marker
        return QString("%1<div type=\"file\">\n%1  <head>%2</head>\n%1  <ab><![CDATA[%3]]></ab>\n%1</div>\n")
            .arg(l_indent, QString(p_item->text()).toHtmlEscaped(), l_text);
    }

    // Work (its texts) or any other vertex (its owned items, recursively)
    const bool l_is_work = p_item->isOfType(M1Env::WORKS_SIID);
    QString l_content;
    for(Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next()){
        if(!l_it.at()->isFullEdge() || l_it.at()->isDead() || !l_it.at()->isOfType(M1Env::OWNS_SIID)) continue;
        Item_lv2* l_child = l_it.at()->getTarget_lv2();
        if(l_is_work && !l_child->isOfType(M1Env::TEXT_SIID)) continue;   // lexicon folders, ...
        l_content += contextElementTei(l_child, p_indent + 1, p_visited, p_warnings);
    }
    if(l_content.isEmpty()) return QString();
    return QString("%1<div type=\"%2\">\n%1  <head>%3</head>\n%4%1</div>\n")
        .arg(l_indent, l_is_work ? "work" : "folder", QString(p_item->text()).toHtmlEscaped(), l_content);
}

/**
 * @brief Builds the context package: one TEI document holding one <div type="context" n="..."> per element of the folder
 * (see contextElementTei()), then a <div type="lexicon"> with the lexicon entries of the elements whose Lexicon box is
 * ticked (see lexiconElements(), collectLexicon(), entryTei())
 * @param p_warnings receives the elements that produced nothing (appended)
 * @return the TEI document, "" if the folder is empty
 */
QString M1MidPlane::AIChatContextFolderInterp::buildContext(QStringList& p_warnings) const{
    const Item_lv2* l_chat = chat();
    const TEI_Container::WithoutIds l_without_ids;
    QSet<unsigned long long> l_visited;
    if(l_chat != nullptr) l_visited.insert(l_chat->item_id());     // a chat never exports itself
    QString l_divs;
    int l_n = 0;
    for(Item_lv2* l_element : contextElements()){
        const QString l_tei = contextElementTei(l_element, 3, l_visited, p_warnings);
        if(l_tei.isEmpty()){
            p_warnings.append(QString("context element \"%1\" has nothing to export").arg(l_element->text()));
            continue;
        }
        l_divs += QString("    <div type=\"context\" n=\"%1\">\n%2    </div>\n").arg(++l_n).arg(l_tei);
    }
    const QList<Item_lv2*> l_entries = lexiconEntries();
    if(!l_entries.isEmpty()){
        l_divs += "    <div type=\"lexicon\">\n";
        for(int i = 0; i < l_entries.size(); i++) l_divs += "      " + entryTei(l_entries[i], i + 1) + "\n";
        l_divs += "    </div>\n";
    }
    if(l_divs.isEmpty()) return QString();
    return QString("<TEI xmlns=\"http://www.tei-c.org/ns/1.0\">\n"
                   "<teiHeader><fileDesc><titleStmt><title>Context of the AI chat \"%1\"</title></titleStmt></fileDesc></teiHeader>\n"
                   "<text>\n  <body>\n%2  </body>\n</text>\n</TEI>\n")
        .arg(l_chat == nullptr ? QString() : QString(l_chat->text()).toHtmlEscaped(), l_divs);
}

/**
 * @brief The lexicon entries of the context: those of the elements whose Lexicon box is ticked (see lexiconElements(),
 * collectLexicon()), in order of first occurrence, without duplicates
 * @return the entries
 */
QList<M1Store::Item_lv2*> M1MidPlane::AIChatContextFolderInterp::lexiconEntries() const{
    const QSet<unsigned long long> l_lexicon_ids = lexiconElements();
    QList<Item_lv2*> l_entries;
    QSet<unsigned long long> l_entry_ids;
    for(Item_lv2* l_element : contextElements())
        if(l_lexicon_ids.contains(l_element->item_id())){
            QSet<unsigned long long> l_lex_visited;
            collectLexicon(l_element, l_lex_visited, l_entries, l_entry_ids);
        }
    return l_entries;
}

/**
 * @brief Collects the lexicon entries of a context element: those linked (OCCLY) to the <name>/<term> chunks of its tree.
 * Same traversal as contextElementTei() (works: their texts, chats: their chat log, other vertices: their owned items)
 * @param p_item the element (or a node below it)
 * @param p_visited items already traversed (updated)
 * @param p_entries receives the entries, in order of first occurrence, without duplicates
 * @param p_entry_ids ItemIDs of p_entries (updated)
 */
void M1MidPlane::AIChatContextFolderInterp::collectLexicon(Item_lv2* p_item, QSet<unsigned long long>& p_visited,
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
    if(p_item->isOfType(M1Env::TEXT_SIID) || std::dynamic_pointer_cast<TEI_Container>(getInterp(p_item)) != nullptr)
        for(const auto& l_child : TEI_Container::teiChildren(p_item)) l_children.append(l_child->myself());
    else if(AIChatInterp::isChat(p_item)) l_children = AIChatInterp::cycles(AIChatInterp::chatLogOf(p_item));
    else{
        const bool l_is_work = p_item->isOfType(M1Env::WORKS_SIID);
        for(Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
               (!l_is_work || l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_SIID)))
                l_children.append(l_it.at()->getTarget_lv2());
    }
    for(Item_lv2* l_child : l_children) collectLexicon(l_child, p_visited, p_entries, p_entry_ids);
}

/**
 * @brief A lexicon entry as a TEI <entry> (key, category, lemma, senses)
 * @param p_entry the lexicon entry (LEXEY)
 * @param p_n its number in the lexicon <div>
 * @return the <entry>
 */
QString M1MidPlane::AIChatContextFolderInterp::entryTei(Item_lv2* p_entry, const int p_n){
    const auto l_entry = std::dynamic_pointer_cast<LexiconEntryInterp>(getInterp(p_entry));
    return l_entry == nullptr ? QString() : l_entry->entryTEIXML(p_n);
}

/** --------------------------------------------------------------- ChatLogInterp -------------------------------------
 * @brief A ChatLogInterp if the item is a full vertex typed AICHL
 * @param p_myself the item
 * @return the new Interp, or nullptr
 */
M1MidPlane::ChatLogInterp* M1MidPlane::ChatLogInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::AICHAT_LOG_SIID)) return new ChatLogInterp(p_myself);
    return nullptr;
}

/**
 * @brief Constructor
 * @param p_myself the chat log
 */
M1MidPlane::ChatLogInterp::ChatLogInterp(M1Store::Item_lv2* p_myself) : TextInterp(p_myself){}

/** --------------------------------------------------------------- ExampleCycleInterp --------------------------------
 * @brief An ExampleCycleInterp if the item is a cycle typed CYCEX
 * @param p_myself the item
 * @return the new Interp, or nullptr
 */
M1MidPlane::ExampleCycleInterp* M1MidPlane::ExampleCycleInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    if(AIChatInterp::isCycle(p_myself) && AIChatInterp::isExampleCycle(p_myself)) return new ExampleCycleInterp(p_myself);
    return nullptr;
}

/**
 * @brief Constructor
 * @param p_myself the cycle
 */
M1MidPlane::ExampleCycleInterp::ExampleCycleInterp(M1Store::Item_lv2* p_myself) : TEI_DivInterp(p_myself){}

/**
 * @brief Icon of the CYCEX type
 */
QIcon* M1MidPlane::ExampleCycleInterp::vertexIcon(const M1Store::Item_lv2* p_edge){
    return M1Store::StorageStatic::getQIcon(M1Env::AICHAT_EXAMPLE_CYCLE_SIID);
}

/**
 * @brief The <div> as by TEI_DivInterp, below a banner saying it is an example cycle (and its rank in the list)
 */
QString M1MidPlane::ExampleCycleInterp::getHtmlVirtual(){
    const QList<Item_lv2*> l_examples = AIChatInterp::exampleCycles();
    int l_rank = 0;
    for(int i = 0; i < l_examples.size(); i++)
        if(l_examples[i]->item_id() == m_myself->item_id()) l_rank = i + 1;
    return QString("<p style=\"background-color: #eef; border: 1px solid #99c; padding: 0.4em; font-size: small;\">"
                   "Example cycle %1 of %2%3: sent to the chatbot as a model of a well-formed exchange "
                   "(see the \"Example cycle\" setting of the AI chats).</p>\n")
               .arg(l_rank).arg(l_examples.size()).arg(l_rank == 1 ? " (the default)" : "") +
           TEI_DivInterp::getHtmlVirtual();
}
