#ifndef APP_LOCK_H
#define APP_LOCK_H

#include <QObject>
#include <QByteArray>
#include <QString>

class AppLock : public QObject
{
    Q_OBJECT
public:
    explicit AppLock(QObject *parent = nullptr);

    bool isUnlocked() const;
    bool hasPasscode() const;

    // Límite de intentos persistente (sobrevive a reinicios de la app)
    int failedAttempts() const;
    qint64 lockoutUntilMs() const;
    int lockoutRemainingSeconds() const;
    // Registra un intento fallido, persiste el estado y devuelve los
    // segundos de bloqueo impuestos (0 si aún no toca bloquear).
    int registerFailedAttempt();
    void clearFailedAttempts();

public slots:
    bool verifyPasscode(const QString &passcode);
    void unlock();
    void lock();
    void setPasscode(const QString &passcode);

signals:
    void passcodeSet();
    void unlocked();
    void locked();

private:
    bool loadConfig();
    bool saveConfig();
    void saveAttemptState();
    QByteArray deriveHash(const QString &passcode, const QByteArray &salt, int iterations) const;

    bool m_unlocked = false;
    QByteArray m_salt;
    QByteArray m_hash;
    int m_iterations = HASH_ITERATIONS;
    int m_failedAttempts = 0;
    qint64 m_lockoutUntilMs = 0;
    // Iteraciones para passcodes nuevos: 600k es la recomendación OWASP
    // actual para PBKDF2-HMAC-SHA256; en escritorio cuesta una fracción
    // de segundo al desbloquear. Los passcodes antiguos se migran solos
    // tras la primera verificación correcta (ver verifyPasscode).
    static const int HASH_ITERATIONS = 600000;
    // Iteraciones de builds antiguos; se usa al verificar configs que no guardaban el valor
    static const int LEGACY_ITERATIONS = 10000;
};

#endif // APP_LOCK_H
