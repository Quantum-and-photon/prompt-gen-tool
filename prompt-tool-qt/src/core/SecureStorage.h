#pragma once

// ============================================================
//  SecureStorage.h — 安全存储 (F-04)
//  使用 Windows DPAPI 保护敏感数据（如 API Key）
//  非 Windows 平台回退到 XOR + Base64 简单加密
// ============================================================

#include <QString>
#include <QByteArray>

class SecureStorage
{
public:
    static SecureStorage& instance();

    // 加密明文，返回 Base64 编码的密文
    QString encrypt(const QString& plaintext);

    // 解密 Base64 编码的密文，返回明文
    QString decrypt(const QString& ciphertext);

    // 检查底层加密引擎是否可用（Windows: DPAPI 可用性）
    bool isAvailable();

private:
    SecureStorage();
    SecureStorage(const SecureStorage&) = delete;
    SecureStorage& operator=(const SecureStorage&) = delete;

    // ---- Windows DPAPI 实现 ----
#ifdef Q_OS_WIN
    bool dpapiEncrypt(const QByteArray& plaintext, QByteArray& encrypted);
    bool dpapiDecrypt(const QByteArray& encrypted, QByteArray& plaintext);
#endif

    // ---- 回退实现：XOR + Base64 ----
    QString xorEncrypt(const QString& plaintext);
    QString xorDecrypt(const QString& ciphertext);

    // 内部密钥种子（XOR 回退用）
    QByteArray m_xorKey;

    bool m_dpapiAvailable;
};