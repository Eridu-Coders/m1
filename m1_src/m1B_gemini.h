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

namespace M1Store{

/**
 * @brief Gemini REST backend of the AI chats (the only Gemini-specific code): model list and streamed generateContent
 *
 * Stateless: every request carries the system part and the whole conversation (see M1MidPlane::AIChatInterp::systemPrompt() and
 * M1MidPlane::AIChatInterp::requestTurns()). The API key and the prices come from the settings file m1_settings.ini in the storage root
 * (see settings()); the key never goes into the graph.
 *
 * One request at a time. Results come as signals: progress() while the answer streams in, then finished() or failed().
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

    /// pseudo-model of the manual relay through the clipboard (build/test phase only)
    static const char* MANUAL_RELAY_MODEL;
    /// thinking levels offered
    static const QStringList& thinkingLevels();

    static QSettings& settings();
    static QString apiKey();
    static int timeoutSeconds();
    static double cost(const Usage& p_usage);

    explicit GeminiBackend(QObject* p_parent = nullptr);
    bool isBusy() const{return m_reply != nullptr;}

    void listModels();
    void generate(const QString& p_model, const QString& p_thinking_level, const QString& p_system,
                  const QList<QPair<QString, QString>>& p_turns);
    void cancel();
signals:
    void modelsListed(const QStringList& p_models);
    void progress(int p_chars, qint64 p_tokens);
    void finished(const QString& p_text, const M1Store::GeminiBackend::Usage& p_usage);
    void failed(const QString& p_error);
private:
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
