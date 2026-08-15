#include "ABTestService.h"
#include <QMutexLocker>

// ===== ABTestVariant =====

QJsonObject ABTestVariant::toJson() const
{
    QJsonObject obj;
    obj["id"] = id;
    obj["label"] = label;
    obj["modelId"] = modelId;
    obj["temperature"] = temperature;
    obj["maxTokens"] = maxTokens;
    obj["output"] = output;
    obj["inputTokens"] = inputTokens;
    obj["outputTokens"] = outputTokens;
    obj["cost"] = cost;
    obj["durationMs"] = durationMs;
    obj["success"] = success;
    obj["errorMessage"] = errorMessage;
    return obj;
}

ABTestVariant ABTestVariant::fromJson(const QJsonObject& json)
{
    ABTestVariant v;
    v.id = json.value("id").toString();
    v.label = json.value("label").toString();
    v.modelId = json.value("modelId").toString();
    v.temperature = json.value("temperature").toDouble(0.7);
    v.maxTokens = json.value("maxTokens").toInt(2048);
    v.output = json.value("output").toString();
    v.inputTokens = json.value("inputTokens").toInt(0);
    v.outputTokens = json.value("outputTokens").toInt(0);
    v.cost = json.value("cost").toDouble(0.0);
    v.durationMs = json.value("durationMs").toInt(0);
    v.success = json.value("success").toBool(false);
    v.errorMessage = json.value("errorMessage").toString();
    return v;
}

// ===== ABTest =====

QJsonObject ABTest::toJson() const
{
    QJsonObject obj;
    obj["id"] = id;
    obj["promptId"] = promptId;
    obj["title"] = title;
    obj["userInput"] = userInput;
    QJsonArray variantArr;
    for (const auto& v : variants) {
        variantArr.append(v.toJson());
    }
    obj["variants"] = variantArr;
    obj["createdAt"] = createdAt.toString(Qt::ISODate);
    obj["winnerVariantId"] = winnerVariantId;
    obj["notes"] = notes;
    return obj;
}

ABTest ABTest::fromJson(const QJsonObject& json)
{
    ABTest t;
    t.id = json.value("id").toString();
    t.promptId = json.value("promptId").toString();
    t.title = json.value("title").toString();
    t.userInput = json.value("userInput").toString();
    const QJsonArray arr = json.value("variants").toArray();
    for (const auto& v : arr) {
        if (v.isObject()) {
            t.variants.append(ABTestVariant::fromJson(v.toObject()));
        }
    }
    t.createdAt = QDateTime::fromString(json.value("createdAt").toString(), Qt::ISODate);
    t.winnerVariantId = json.value("winnerVariantId").toString();
    t.notes = json.value("notes").toString();
    return t;
}

// ===== ABTestService =====

ABTestService* ABTestService::instance()
{
    static ABTestService s_instance;
    return &s_instance;
}

ABTestService::ABTestService(QObject* parent)
    : QObject(parent)
{
    loadTests();
}

ABTestService::~ABTestService()
{
    saveTests();
}

QString ABTestService::storagePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::currentPath();
    }
    QDir().mkpath(dir);
    return dir + QStringLiteral("/ab_tests.json");
}

void ABTestService::loadTests()
{
    QMutexLocker locker(&m_mutex);
    QFile file(storagePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) return;
    if (!doc.isArray()) return;

    m_tests.clear();
    const QJsonArray arr = doc.array();
    for (const auto& v : arr) {
        if (v.isObject()) {
            m_tests.append(ABTest::fromJson(v.toObject()));
        }
    }
}

void ABTestService::saveTests()
{
    QMutexLocker locker(&m_mutex);
    QJsonArray arr;
    for (const auto& t : m_tests) {
        arr.append(t.toJson());
    }
    QJsonDocument doc(arr);

    QFile file(storagePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
    }
}

int ABTestService::indexOfTest(const QString& id) const
{
    for (int i = 0; i < m_tests.size(); ++i) {
        if (m_tests[i].id == id) return i;
    }
    return -1;
}

QString ABTestService::createTest(const QString& promptId, const QString& title,
                                  const QString& userInput, const QList<ABTestVariant>& variants)
{
    ABTest test;
    test.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    test.promptId = promptId;
    test.title = title;
    test.userInput = userInput;
    test.createdAt = QDateTime::currentDateTime();
    test.variants = variants;

    // 为缺少 ID 的变体生成 ID
    for (auto& v : test.variants) {
        if (v.id.isEmpty()) {
            v.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
    }

    {
        QMutexLocker locker(&m_mutex);
        m_tests.append(test);
    }
    saveTests();
    emit testCreated(test);
    return test.id;
}

bool ABTestService::updateTest(const ABTest& test)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTest(test.id);
        if (idx < 0) return false;
        m_tests[idx] = test;
    }
    saveTests();
    emit testUpdated(test);
    return true;
}

bool ABTestService::deleteTest(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTest(id);
        if (idx < 0) return false;
        m_tests.removeAt(idx);
    }
    saveTests();
    emit testDeleted(id);
    return true;
}

ABTest ABTestService::getTest(const QString& id)
{
    QMutexLocker locker(&m_mutex);
    const int idx = indexOfTest(id);
    if (idx < 0) return ABTest();
    return m_tests[idx];
}

QList<ABTest> ABTestService::allTests()
{
    QMutexLocker locker(&m_mutex);
    return m_tests;
}

QList<ABTest> ABTestService::testsOf(const QString& promptId)
{
    QMutexLocker locker(&m_mutex);
    QList<ABTest> result;
    for (const auto& t : m_tests) {
        if (t.promptId == promptId) result.append(t);
    }
    return result;
}

bool ABTestService::setWinner(const QString& testId, const QString& variantId)
{
    ABTest test;
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTest(testId);
        if (idx < 0) return false;
        m_tests[idx].winnerVariantId = variantId;
        test = m_tests[idx];
    }
    saveTests();
    emit winnerSet(testId, variantId);
    emit testUpdated(test);
    return true;
}

bool ABTestService::updateVariantResult(const QString& testId, const QString& variantId,
                                        const ABTestVariant& result)
{
    ABTest test;
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTest(testId);
        if (idx < 0) return false;

        bool found = false;
        for (auto& v : m_tests[idx].variants) {
            if (v.id == variantId) {
                ABTestVariant updated = result;
                if (updated.id.isEmpty()) {
                    updated.id = variantId;
                }
                v = updated;
                found = true;
                break;
            }
        }
        if (!found) return false;
        test = m_tests[idx];
    }
    saveTests();
    emit testUpdated(test);
    return true;
}