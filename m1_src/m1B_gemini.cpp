#include "m1B_gemini.h"
#include "m1A_constants.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QDir>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(g_cat_gemini, "store.gemini")

static const char* GEMINI_BASE_URL = "https://generativelanguage.googleapis.com/v1beta/";


/**
 * @brief The thinking levels offered (generationConfig.thinkingConfig.thinkingLevel)
 * @return minimal, low, medium, high
 */
const QStringList& M1Store::GeminiBackend::thinkingLevels(){
    static const QStringList ls_levels = {"minimal", "low", "medium", "high"};
    return ls_levels;
}

/**
 * @brief The settings file m1_settings.ini in the storage root (STORE_DATA_PATH). Missing keys are written with their
 * default values on first use, so that the file shows everything that can be set
 *
 * - [gemini] api_key, default_model, timeout_seconds
 * - prices, in dollars per million tokens, one section per model, [price_<model>] (e.g. [price_gemini-4-carbon]), with
 *   [price_default] for the models that have none: input, cached, output (thinking included) and, only for the models
 *   whose price is higher above LONG_PROMPT_TOKENS prompt tokens, input_long, cached_long, output_long (see prices())
 *
 * The global prices of the first versions (gemini/price_input, ...) are removed.
 * @return the settings
 */
QSettings& M1Store::GeminiBackend::settings(){
    static QSettings* ls_settings = nullptr;
    if(ls_settings == nullptr){
        ls_settings = new QSettings(QDir(M1Env::STORE_DATA_PATH).filePath("m1_settings.ini"), QSettings::IniFormat);
        // gemini-4-carbon prices: Google pricing page, December 2026 (no long-context prices)
        const QList<QPair<const char*, QVariant>> l_defaults = {
            {"gemini/api_key", QString()}, {"gemini/default_model", "gemini-4-carbon"}, {"gemini/timeout_seconds", 600},
            {"price_gemini-4-carbon/input", 4.0}, {"price_gemini-4-carbon/cached", 0.2}, {"price_gemini-4-carbon/output", 20.0},
            {"price_default/input", 4.0}, {"price_default/cached", 0.2}, {"price_default/output", 20.0}};
        for(const auto& l_pair : l_defaults)
            if(!ls_settings->contains(l_pair.first)) ls_settings->setValue(l_pair.first, l_pair.second);
        for(const char* l_old : {"gemini/price_input", "gemini/price_cached", "gemini/price_output",
                                 "gemini/price_input_long", "gemini/price_cached_long", "gemini/price_output_long"})
            ls_settings->remove(l_old);
        ls_settings->sync();
    }
    return *ls_settings;
}

/// the Gemini API key ("" if not set)
QString M1Store::GeminiBackend::apiKey(){return settings().value("gemini/api_key").toString().trimmed();}

/// request timeout, in seconds (at least 30)
int M1Store::GeminiBackend::timeoutSeconds(){return std::max(30, settings().value("gemini/timeout_seconds", 600).toInt());}

/**
 * @brief The prices of a model: its [price_<model>] section of the settings file if it has one, [price_default] otherwise
 * @param p_model the model name
 * @return the prices (long-context prices < 0 if the section has none)
 */
M1Store::GeminiBackend::Prices M1Store::GeminiBackend::prices(const QString& p_model){
    QSettings& l_s = settings();
    const QString l_group = l_s.contains(QString("price_%1/input").arg(p_model)) ? QString("price_%1").arg(p_model) : QString("price_default");
    Prices l_ret;
    l_ret.m_input = l_s.value(l_group + "/input", 0.0).toDouble();
    l_ret.m_cached = l_s.value(l_group + "/cached", 0.0).toDouble();
    l_ret.m_output = l_s.value(l_group + "/output", 0.0).toDouble();
    l_ret.m_input_long = l_s.value(l_group + "/input_long", -1.0).toDouble();
    l_ret.m_cached_long = l_s.value(l_group + "/cached_long", -1.0).toDouble();
    l_ret.m_output_long = l_s.value(l_group + "/output_long", -1.0).toDouble();
    return l_ret;
}

/**
 * @brief Cost estimate of a request from its token counts and the prices of its model (see prices()); the long-context
 * prices apply above LONG_PROMPT_TOKENS prompt tokens, if the model has some
 * @param p_model the model name
 * @param p_usage the token counts
 * @return the cost, in dollars
 */
double M1Store::GeminiBackend::cost(const QString& p_model, const Usage& p_usage){
    const Prices l_p = prices(p_model);
    const bool l_long = p_usage.m_prompt > LONG_PROMPT_TOKENS;
    const double l_in = (l_long && l_p.m_input_long >= 0) ? l_p.m_input_long : l_p.m_input;
    const double l_cached = (l_long && l_p.m_cached_long >= 0) ? l_p.m_cached_long : l_p.m_cached;
    const double l_out = (l_long && l_p.m_output_long >= 0) ? l_p.m_output_long : l_p.m_output;
    return ((p_usage.m_prompt - p_usage.m_cached) * l_in + p_usage.m_cached * l_cached +
            (p_usage.m_output + p_usage.m_thoughts) * l_out) / 1e6;
}

/**
 * @brief Constructor
 * @param p_parent parent object
 */
M1Store::GeminiBackend::GeminiBackend(QObject* p_parent) : QObject(p_parent){
    m_nam = new QNetworkAccessManager(this);
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this, [this](){
        if(m_reply == nullptr) return;
        m_stream_error = QString("no complete answer after %1 seconds (timeout, see m1_settings.ini)").arg(timeoutSeconds());
        m_reply->abort();
    });
}

/**
 * @brief Asks for the list of the models supporting generateContent; result through modelsListed() (empty list on
 * failure, e.g. no API key or no network)
 */
void M1Store::GeminiBackend::listModels(){
    if(apiKey().isEmpty()){
        emit modelsListed(QStringList());
        return;
    }
    QNetworkRequest l_request(QUrl(QString(GEMINI_BASE_URL) + "models?pageSize=1000"));
    l_request.setRawHeader("x-goog-api-key", apiKey().toUtf8());
    QNetworkReply* l_reply = m_nam->get(l_request);
    connect(l_reply, &QNetworkReply::finished, this, [this, l_reply](){
        QStringList l_models;
        if(l_reply->error() == QNetworkReply::NoError){
            const QJsonArray l_array = QJsonDocument::fromJson(l_reply->readAll()).object().value("models").toArray();
            for(const QJsonValue& l_v : l_array){
                const QJsonObject l_model = l_v.toObject();
                QString l_name = l_model.value("name").toString();
                if(l_name.startsWith("models/")) l_name = l_name.mid(7);
                if(l_name.startsWith("gemini") && l_model.value("supportedGenerationMethods").toArray().contains("generateContent"))
                    l_models.append(l_name);
            }
        }
        else qCDebug(g_cat_gemini) << "model list failed:" << l_reply->errorString();
        l_reply->deleteLater();
        emit modelsListed(l_models);
    });
}

/**
 * @brief The body of a generateContent request. The API builds the prompt from it in a fixed order (generation config,
 * system part, then the turns in order), so that the implicit cache applies as long as these do not change
 * @param p_thinking_level thinking level ("" --> model default)
 * @param p_system system instruction
 * @param p_turns conversation, (role, text) pairs with role = "user" or "model"
 * @return the body
 */
QJsonObject M1Store::GeminiBackend::requestBody(const QString& p_thinking_level, const QString& p_system,
                                                const QList<QPair<QString, QString>>& p_turns){
    QJsonArray l_contents;
    for(const auto& l_turn : p_turns)
        l_contents.append(QJsonObject{{"role", l_turn.first}, {"parts", QJsonArray{QJsonObject{{"text", l_turn.second}}}}});
    QJsonObject l_body{{"systemInstruction", QJsonObject{{"parts", QJsonArray{QJsonObject{{"text", p_system}}}}}},
                       {"contents", l_contents}};
    if(p_thinking_level.length() > 0)
        l_body["generationConfig"] = QJsonObject{{"thinkingConfig", QJsonObject{{"thinkingLevel", p_thinking_level}}}};
    return l_body;
}

/**
 * @brief Counts the prompt tokens of a request (countTokens, free). Result through tokensCounted()
 *
 * The request is counted as a whole (generateContentRequest: system part included). Should the API refuse that form,
 * the count is made again with the system part as a first user turn (same text, nearly the same count).
 * @param p_model model name (without "models/")
 * @param p_system system instruction
 * @param p_turns conversation, (role, text) pairs (at least one)
 */
void M1Store::GeminiBackend::countTokens(const QString& p_model, const QString& p_system, const QList<QPair<QString, QString>>& p_turns){
    if(apiKey().isEmpty()){
        emit tokensCounted(-1, QString("no Gemini API key: set gemini/api_key in %1").arg(settings().fileName()));
        return;
    }
    QJsonObject l_request = requestBody(QString(), p_system, p_turns);
    l_request["model"] = "models/" + p_model;
    QList<QPair<QString, QString>> l_turns = p_turns;
    l_turns.prepend({"user", p_system});
    QJsonObject l_fallback = requestBody(QString(), QString(), l_turns);
    l_fallback.remove("systemInstruction");
    l_fallback.remove("generationConfig");
    postCount(p_model, QJsonObject{{"generateContentRequest", l_request}}, l_fallback);
}

/**
 * @brief Posts a countTokens request
 * @param p_model model name
 * @param p_body the body
 * @param p_fallback_body body to try if this one is refused (HTTP 400), empty object --> none
 */
void M1Store::GeminiBackend::postCount(const QString& p_model, const QJsonObject& p_body, const QJsonObject& p_fallback_body){
    QNetworkRequest l_request(QUrl(QString(GEMINI_BASE_URL) + "models/" + p_model + ":countTokens"));
    l_request.setRawHeader("x-goog-api-key", apiKey().toUtf8());
    l_request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    l_request.setTransferTimeout(60000);
    QNetworkReply* l_reply = m_nam->post(l_request, QJsonDocument(p_body).toJson(QJsonDocument::Compact));
    connect(l_reply, &QNetworkReply::finished, this, [this, l_reply, p_model, p_fallback_body](){
        l_reply->deleteLater();
        const int l_status = l_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject l_obj = QJsonDocument::fromJson(l_reply->readAll()).object();
        if(l_status == 200 && l_reply->error() == QNetworkReply::NoError && l_obj.contains("totalTokens")){
            emit tokensCounted(l_obj.value("totalTokens").toInteger(), QString());
            return;
        }
        const QString l_message = l_obj.value("error").toObject().value("message").toString();
        qCDebug(g_cat_gemini) << "countTokens failed:" << l_status << l_message;
        if(l_status == 400 && !p_fallback_body.isEmpty()){
            postCount(p_model, p_fallback_body, QJsonObject());
            return;
        }
        emit tokensCounted(-1, QString("HTTP %1: %2").arg(l_status).arg(l_message.length() > 0 ? l_message : l_reply->errorString()));
    });
}

/**
 * @brief Sends a streamed generateContent request. Results through progress(), then finished() or failed()
 * @param p_model model name (without "models/")
 * @param p_thinking_level thinking level ("" --> model default)
 * @param p_system system instruction
 * @param p_turns conversation, (role, text) pairs with role = "user" or "model", ending with a user turn
 */
void M1Store::GeminiBackend::generate(const QString& p_model, const QString& p_thinking_level, const QString& p_system,
                                      const QList<QPair<QString, QString>>& p_turns){
    if(isBusy()){
        emit failed("a request is already in progress");
        return;
    }
    if(apiKey().isEmpty()){
        emit failed(QString("no Gemini API key: set gemini/api_key in %1").arg(settings().fileName()));
        return;
    }
    const QJsonObject l_body = requestBody(p_thinking_level, p_system, p_turns);

    QNetworkRequest l_request(QUrl(QString(GEMINI_BASE_URL) + "models/" + p_model + ":streamGenerateContent?alt=sse"));
    l_request.setRawHeader("x-goog-api-key", apiKey().toUtf8());
    l_request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    l_request.setTransferTimeout(0);

    m_buffer.clear();
    m_text.clear();
    m_usage = Usage();
    m_stream_error.clear();
    m_cancelled = false;
    m_reply = m_nam->post(l_request, QJsonDocument(l_body).toJson(QJsonDocument::Compact));
    connect(m_reply, &QNetworkReply::readyRead, this, &GeminiBackend::onReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &GeminiBackend::onFinished);
    m_timeout->start(timeoutSeconds() * 1000);
    qCDebug(g_cat_gemini) << "request sent to" << p_model << "turns:" << p_turns.size();
}

/**
 * @brief Cancels the request in progress (failed() is emitted with "cancelled")
 */
void M1Store::GeminiBackend::cancel(){
    if(m_reply == nullptr) return;
    m_cancelled = true;
    m_reply->abort();
}

/**
 * @brief Stream data: complete SSE lines are parsed (parseLine()), the rest is kept for the next call
 */
void M1Store::GeminiBackend::onReadyRead(){
    // an HTTP error body is plain JSON, read at the end (onFinished())
    if(m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400) return;
    m_buffer += m_reply->readAll();
    qsizetype l_nl;
    while((l_nl = m_buffer.indexOf('\n')) >= 0){
        parseLine(m_buffer.left(l_nl).trimmed());
        m_buffer.remove(0, l_nl + 1);
    }
}

/**
 * @brief One SSE line: "data: {GenerateContentResponse}" --> answer text (thought parts excluded), usage, errors
 * @param p_line the line, trimmed
 */
void M1Store::GeminiBackend::parseLine(const QByteArray& p_line){
    if(!p_line.startsWith("data:")) return;
    const QJsonObject l_obj = QJsonDocument::fromJson(p_line.mid(5).trimmed()).object();
    if(l_obj.contains("error")){
        m_stream_error = l_obj.value("error").toObject().value("message").toString();
        return;
    }
    const QJsonArray l_candidates = l_obj.value("candidates").toArray();
    if(!l_candidates.isEmpty()){
        const QJsonObject l_candidate = l_candidates.first().toObject();
        for(const QJsonValue& l_part : l_candidate.value("content").toObject().value("parts").toArray())
            if(!l_part.toObject().value("thought").toBool()) m_text += l_part.toObject().value("text").toString();
        const QString l_finish = l_candidate.value("finishReason").toString();
        if(l_finish.length() > 0 && l_finish != "STOP")
            m_stream_error = QString("the answer was stopped by the API (finishReason %1)").arg(l_finish);
    }
    const QJsonObject l_meta = l_obj.value("usageMetadata").toObject();
    if(!l_meta.isEmpty()){
        m_usage.m_prompt = l_meta.value("promptTokenCount").toInteger();
        m_usage.m_cached = l_meta.value("cachedContentTokenCount").toInteger();
        m_usage.m_output = l_meta.value("candidatesTokenCount").toInteger();
        m_usage.m_thoughts = l_meta.value("thoughtsTokenCount").toInteger();
    }
    emit progress(m_text.length(), m_usage.m_output + m_usage.m_thoughts);
}

/**
 * @brief End of the request: finished() with the whole answer, or failed() with the reason
 */
void M1Store::GeminiBackend::onFinished(){
    m_timeout->stop();
    QNetworkReply* l_reply = m_reply;
    m_reply = nullptr;
    const int l_status = l_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QString l_error;
    if(m_cancelled) l_error = "cancelled";
    else if(m_stream_error.length() > 0) l_error = m_stream_error;
    else if(l_status >= 400 || l_reply->error() != QNetworkReply::NoError){
        const QString l_message = QJsonDocument::fromJson(l_reply->readAll()).object().value("error").toObject().value("message").toString();
        l_error = QString("HTTP %1: %2").arg(l_status).arg(l_message.length() > 0 ? l_message : l_reply->errorString());
    }
    else{
        if(m_buffer.trimmed().length() > 0) parseLine(m_buffer.trimmed());
        if(m_text.trimmed().isEmpty()) l_error = "empty answer";
    }
    l_reply->deleteLater();
    qCDebug(g_cat_gemini) << "request finished:" << (l_error.isEmpty() ? QString("%1 chars").arg(m_text.length()) : l_error);
    if(l_error.isEmpty()) emit finished(m_text, m_usage);
    else emit failed(l_error);
}
