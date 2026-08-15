#include "SecureStorage.h"
#include <QDebug>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

// ============================================================
//  SecureStorage 实现
// ============================================================

SecureStorage& SecureStorage::instance()
{
    static SecureStorage s;
    return s;
}

SecureStorage::SecureStorage()
    : m_dpapiAvailable(false)
{
    // XOR 回退密钥种子
    m_xorKey = QByteArray("PGT-SecureStorage-2024-v1");

#ifdef Q_OS_WIN
    // Windows 平台默认假定 DPAPI 可用，实际调用失败时自动回退
    m_dpapiAvailable = true;
#endif
}

bool SecureStorage::isAvailable()
{
#ifdef Q_OS_WIN
    return m_dpapiAvailable;
#else
    // 非 Windows 平台始终有 XOR 回退
    return true;
#endif
}

QString SecureStorage::encrypt(const QString& plaintext)
{
    if (plaintext.isEmpty()) {
        return QString();
    }

#ifdef Q_OS_WIN
    if (m_dpapiAvailable) {
        QByteArray plainBytes = plaintext.toUtf8();
        QByteArray encrypted;
        if (dpapiEncrypt(plainBytes, encrypted)) {
            return QString::fromLatin1(encrypted.toBase64());
        }
        // DPAPI 失败，回退到 XOR
        qWarning() << "DPAPI 加密失败，回退到 XOR+Base64";
        m_dpapiAvailable = false;
    }
#endif

    return xorEncrypt(plaintext);
}

QString SecureStorage::decrypt(const QString& ciphertext)
{
    if (ciphertext.isEmpty()) {
        return QString();
    }

    // 先尝试 DPAPI 解密（Base64 解码后的数据）
    // 如果失败，尝试 XOR 解密（兼容旧数据）
#ifdef Q_OS_WIN
    if (m_dpapiAvailable) {
        QByteArray encrypted = QByteArray::fromBase64(ciphertext.toLatin1());
        QByteArray plainBytes;
        if (dpapiDecrypt(encrypted, plainBytes)) {
            return QString::fromUtf8(plainBytes);
        }
        // DPAPI 解密失败，可能是旧数据（XOR 加密），尝试 XOR
    }
#endif

    return xorDecrypt(ciphertext);
}

// ============================================================
//  Windows DPAPI 实现
// ============================================================

#ifdef Q_OS_WIN

bool SecureStorage::dpapiEncrypt(const QByteArray& plaintext, QByteArray& encrypted)
{
    DATA_BLOB inputBlob;
    inputBlob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.constData()));
    inputBlob.cbData = static_cast<DWORD>(plaintext.size());

    DATA_BLOB outputBlob;
    ZeroMemory(&outputBlob, sizeof(outputBlob));

    BOOL result = CryptProtectData(
        &inputBlob,         // 输入数据
        L"PromptGenTool",   // 描述（可选）
        nullptr,            // 附加熵（可选）
        nullptr,            // 保留
        nullptr,            // 提示结构（可选）
        0,                  // 标志
        &outputBlob         // 输出
    );

    if (!result) {
        qWarning("DPAPI CryptProtectData 失败，错误码: %lu", GetLastError());
        return false;
    }

    encrypted = QByteArray(reinterpret_cast<const char*>(outputBlob.pbData),
                          static_cast<int>(outputBlob.cbData));

    // 释放 DPAPI 分配的内存
    if (outputBlob.pbData) {
        LocalFree(outputBlob.pbData);
    }

    return true;
}

bool SecureStorage::dpapiDecrypt(const QByteArray& encrypted, QByteArray& plaintext)
{
    DATA_BLOB inputBlob;
    inputBlob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(encrypted.constData()));
    inputBlob.cbData = static_cast<DWORD>(encrypted.size());

    DATA_BLOB outputBlob;
    ZeroMemory(&outputBlob, sizeof(outputBlob));

    LPWSTR description = nullptr;

    BOOL result = CryptUnprotectData(
        &inputBlob,         // 输入数据
        &description,       // 描述输出（可选）
        nullptr,            // 附加熵
        nullptr,            // 保留
        nullptr,            // 提示结构
        0,                  // 标志
        &outputBlob         // 输出
    );

    if (!result) {
        qWarning("DPAPI CryptUnprotectData 失败，错误码: %lu", GetLastError());
        return false;
    }

    plaintext = QByteArray(reinterpret_cast<const char*>(outputBlob.pbData),
                           static_cast<int>(outputBlob.cbData));

    if (description) {
        LocalFree(description);
    }
    if (outputBlob.pbData) {
        LocalFree(outputBlob.pbData);
    }

    return true;
}

#endif // Q_OS_WIN

// ============================================================
//  XOR + Base64 回退实现
// ============================================================

QString SecureStorage::xorEncrypt(const QString& plaintext)
{
    QByteArray data = plaintext.toUtf8();
    const QByteArray& key = m_xorKey;

    // XOR 加密
    for (int i = 0; i < data.size(); ++i) {
        data[i] = data[i] ^ key[i % key.size()];
    }

    return QString::fromLatin1(data.toBase64());
}

QString SecureStorage::xorDecrypt(const QString& ciphertext)
{
    QByteArray data = QByteArray::fromBase64(ciphertext.toLatin1());
    const QByteArray& key = m_xorKey;

    // XOR 解密（与加密相同操作）
    for (int i = 0; i < data.size(); ++i) {
        data[i] = data[i] ^ key[i % key.size()];
    }

    return QString::fromUtf8(data);
}