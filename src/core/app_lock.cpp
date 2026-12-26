#include "app_lock.h"
#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QSettings>
#include <QFile>
#include <QDebug>
#include <QDateTime>
#include <QDir>

AppLock::AppLock(QObject *parent) : QObject(parent), m_unlocked(false)
{
    // Asegurar que el directorio de datos existe
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);

    loadConfig();
}

bool AppLock::loadConfig()
{
    QSettings settings;
    settings.beginGroup("security");

    m_hash = settings.value("hash").toByteArray();
    m_salt = settings.value("salt").toByteArray();
    // Configs antiguas no guardaban "iterations": se asume el valor legacy (10k)
    m_iterations = settings.value("iterations", LEGACY_ITERATIONS).toInt();
    m_failedAttempts = settings.value("failedAttempts", 0).toInt();
    m_lockoutUntilMs = settings.value("lockoutUntilMs", 0).toLongLong();
    settings.endGroup();

#if defined(Q_OS_UNIX)
    QString fileName = settings.fileName();
    if (!fileName.isEmpty() && QFile::exists(fileName)) {
        // Blindaje de permisos 0600 (solo lectura y escritura para el propietario)
        QFile::setPermissions(fileName, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
#endif

    if (m_hash.isEmpty() || m_salt.isEmpty()) {
        m_hash = QByteArray();
        m_salt = QByteArray();
        m_iterations = HASH_ITERATIONS;
        m_failedAttempts = 0;
        m_lockoutUntilMs = 0;
        m_unlocked = true;

        qDebug() << "Sin configuración previa. Modo desbloqueado por defecto.";
        return false;
    }

    m_unlocked = false;
    qDebug() << "Configuración cargada. Bloqueado al inicio.";
    return true;
}

bool AppLock::saveConfig()
{
    QSettings settings;
    settings.beginGroup("security");
    settings.setValue("hash", m_hash);
    settings.setValue("salt", m_salt);
    settings.setValue("iterations", m_iterations);
    settings.setValue("failedAttempts", m_failedAttempts);
    settings.setValue("lockoutUntilMs", m_lockoutUntilMs);
    settings.endGroup();
    settings.sync();

    bool ok = (settings.status() == QSettings::NoError);
    if (!ok) {
        qWarning() << "Error al guardar configuración de seguridad en QSettings:" << settings.status();
    } else {
        qDebug() << "Configuración guardada correctamente.";
#if defined(Q_OS_UNIX)
        QString fileName = settings.fileName();
        if (!fileName.isEmpty() && QFile::exists(fileName)) {
            // Blindaje estricto 0600 tras guardar
            QFile::setPermissions(fileName, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        }
#endif
    }
    return ok;
}

bool AppLock::isUnlocked() const
{
    return m_unlocked;
}

bool AppLock::hasPasscode() const
{
    return !m_hash.isEmpty();
}

int AppLock::failedAttempts() const
{
    return m_failedAttempts;
}

qint64 AppLock::lockoutUntilMs() const
{
    return m_lockoutUntilMs;
}

int AppLock::lockoutRemainingSeconds() const
{
    const qint64 remainingMs = m_lockoutUntilMs - QDateTime::currentMSecsSinceEpoch();
    if (remainingMs <= 0) return 0;
    return static_cast<int>((remainingMs + 999) / 1000);
}

void AppLock::saveAttemptState()
{
    QSettings settings;
    settings.beginGroup("security");
    settings.setValue("failedAttempts", m_failedAttempts);
    settings.setValue("lockoutUntilMs", m_lockoutUntilMs);
    settings.endGroup();
    settings.sync();
#if defined(Q_OS_UNIX)
    const QString fileName = settings.fileName();
    if (!fileName.isEmpty() && QFile::exists(fileName)) {
        QFile::setPermissions(fileName, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
#endif
}

int AppLock::registerFailedAttempt()
{
    ++m_failedAttempts;
    int lockoutSec = 0;
    if (m_failedAttempts >= 8) {
        lockoutSec = 300;
    } else if (m_failedAttempts == 7) {
        lockoutSec = 120;
    } else if (m_failedAttempts == 6) {
        lockoutSec = 60;
    } else if (m_failedAttempts == 5) {
        lockoutSec = 30;
    } else if (m_failedAttempts == 4) {
        lockoutSec = 10;
    } else if (m_failedAttempts == 3) {
        lockoutSec = 3;
    }
    if (lockoutSec > 0) {
        m_lockoutUntilMs = QDateTime::currentMSecsSinceEpoch() + lockoutSec * 1000LL;
    }
    saveAttemptState();
    return lockoutSec;
}

void AppLock::clearFailedAttempts()
{
    if (m_failedAttempts == 0 && m_lockoutUntilMs == 0) return;
    m_failedAttempts = 0;
    m_lockoutUntilMs = 0;
    saveAttemptState();
}

QByteArray AppLock::deriveHash(const QString &passcode, const QByteArray &salt, int iterations) const
{
    // PBKDF2 real con QPasswordDigestor (Qt 5.10+)
    return QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256,
        passcode.toUtf8(),
        salt,
        iterations,
        32 // longitud de clave = 32 bytes (SHA-256)
    );
}

void AppLock::setPasscode(const QString &passcode)
{
    // Cambiar o eliminar la contraseña limpia el contador de intentos
    m_failedAttempts = 0;
    m_lockoutUntilMs = 0;

    if (passcode.isEmpty()) {
        m_hash = QByteArray();
        m_salt = QByteArray();
        saveConfig();
        emit passcodeSet();
        return;
    }

    // Generar salt aleatorio de 16 bytes con el generador del sistema,
    // que es el recomendado por Qt para uso criptográfico
    QByteArray salt(16, '\0');
    QRandomGenerator::system()->fillRange(
        reinterpret_cast<quint32*>(salt.data()), salt.size() / sizeof(quint32));

    m_salt = salt;
    m_iterations = HASH_ITERATIONS;
    m_hash = deriveHash(passcode, m_salt, m_iterations);

    saveConfig();
    emit passcodeSet();
}

bool AppLock::verifyPasscode(const QString &passcode)
{
    if (m_hash.isEmpty()) return true; // Sin passcode configurado
    QByteArray test = deriveHash(passcode, m_salt, m_iterations);
    // Comparación en tiempo constante para evitar ataques de temporización
    if (test.size() != m_hash.size()) {
        test.fill('\0');
        return false;
    }
    volatile quint8 diff = 0;
    const int n = test.size();
    for (int i = 0; i < n; ++i) {
        diff |= static_cast<quint8>(test[i] ^ m_hash[i]);
    }
    // Zeroing del buffer derivado en memoria
    test.fill('\0');
    if (diff != 0) return false;

    // Migración transparente: si el passcode se guardó con menos
    // iteraciones de las actuales, se re-deriva ahora que conocemos
    // el texto correcto. Sin migración destructiva ni pedir nada.
    if (m_iterations < HASH_ITERATIONS) {
        setPasscode(passcode);
    }
    return true;
}

void AppLock::unlock()
{
    m_unlocked = true;
    emit unlocked();
}

void AppLock::lock()
{
    m_unlocked = false;
    emit locked();
}
