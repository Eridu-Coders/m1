#ifndef M1B_GEMINI_H
#define M1B_GEMINI_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QPair>
#include <QByteArray>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class QSettings;
class QJsonObject;

namespace M1Store{

/**
 * @brief Gemini REST backend of the AI chats (the only Gemini-specific code): model list and streamed generateContent
 *
 * Stateless: every request carries the system part and the whole conversation (see M1MidPlane::AIChatInterp::systemPrompt() and
 * M1MidPlane::AIChatInterp::requestTurns()). The API key and the prices come from the settings file m1_settings.ini in the storage root
 * (see settings()); the key never goes into the graph.
 *
 * Caching: the Gemini 4 models only have implicit caching (the longest prefix shared with a recent request is billed at the
 * cached price, best effort). Every request is therefore built with its stable part first (system part, then the
 * conversation in order) and nothing volatile in it.
 *
 * One generate request at a time. Results come as signals: progress() while the answer streams in, then finished() or failed().
 * Token counting (countTokens()) is independent of it: result through tokensCounted().
 */
class GeminiBackend : public QObject{
    Q_OBJECT
public:
    /// token counts reported by the API (usageMetadata of the last streamed chunk)
    struct Usage{
        qint64 m_prompt = 0;        ///< promptTokenCount (cached tokens included)
        qint64 m_cached = 0;        ///< cachedContentTokenCount
        qint64 m_output = 0;        ///< candidatesTokenCount
        qint64 m_thoughts = 0;      ///< thoughtsTokenCount (billed as output)
    };

    /// thinking levels offered
    static const QStringList& thinkingLevels();

    static QSettings& settings();
    static QString apiKey();
    static int timeoutSeconds();
    /// prices of a model, in dollars per million tokens (see prices())
    struct Prices{
        double m_input = 0.0;           ///< prompt tokens (not cached)
        double m_cached = 0.0;          ///< cached prompt tokens
        double m_output = 0.0;          ///< output tokens, thinking included
        double m_input_long = -1.0;     ///< above LONG_PROMPT_TOKENS prompt tokens (< 0: same as m_input)
        double m_cached_long = -1.0;    ///< idem, cached
        double m_output_long = -1.0;    ///< idem, output
    };
    /// prompt size above which the long-context prices apply (if the model has some)
    static constexpr qint64 LONG_PROMPT_TOKENS = 200000;
    /// minimum prompt size for the implicit cache to apply (Gemini 4 models)
    static constexpr qint64 MIN_CACHED_TOKENS = 4096;
    static Prices prices(const QString& p_model);
    static double cost(const QString& p_model, const Usage& p_usage);

    explicit GeminiBackend(QObject* p_parent = nullptr);
    bool isBusy() const{return m_reply != nullptr;}

    void listModels();
    void generate(const QString& p_model, const QString& p_thinking_level, const QString& p_system,
                  const QList<QPair<QString, QString>>& p_turns);
    void cancel();
    void countTokens(const QString& p_model, const QString& p_system, const QList<QPair<QString, QString>>& p_turns);
signals:
    void modelsListed(const QStringList& p_models);
    void progress(int p_chars, qint64 p_tokens);
    void finished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage);
    void failed(const QString& p_error);
    /// result of countTokens(): the token count (-1 on failure, with the reason in p_error)
    void tokensCounted(qint64 p_tokens, const QString& p_error);
private:
    static QJsonObject requestBody(const QString& p_thinking_level, const QString& p_system, const QList<QPair<QString, QString>>& p_turns);
    void postCount(const QString& p_model, const QJsonObject& p_body, const QJsonObject& p_fallback_body);
    void onReadyRead();
    void onFinished();
    void parseLine(const QByteArray& p_line);

    QNetworkAccessManager* m_nam;
    QNetworkReply* m_reply = nullptr;       ///< generate request in progress
    QTimer* m_timeout;
    QByteArray m_buffer;                    ///< incomplete SSE line
    QString m_text;                         ///< answer received so far (thoughts excluded)
    Usage m_usage;
    QString m_stream_error;                 ///< error reported inside the stream
    bool m_cancelled = false;
};

} // namespace M1Store

#endif // M1B_GEMINI_H
