// ModelHubPage.cpp — 模型广场页面实现（已知模型 + 当前提供商）

#include "ModelHubPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/ConfigManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QBrush>
#include <QMessageBox>

// ============================================================
//  已知模型规格（内置静态列表，无 DB 模型表）
// ============================================================
namespace {

struct ModelSpec {
    QString provider;        // 展示名
    QString providerKey;     // openai/anthropic/google/zhipu/alibaba
    QString providerColor;
    QString name;
    QString modelId;         // 版本/模型 ID
    int     contextLength;
    QString inputPrice;      // 每 1M token
    QString outputPrice;     // 每 1M token
    QStringList capabilities;
    QString desc;
};

const QList<ModelSpec>& knownModels()
{
    static const QList<ModelSpec> models = {
        {QStringLiteral("OpenAI"),    QStringLiteral("openai"),
         QStringLiteral("#10a37f"),
         QStringLiteral("GPT-4"),
         QStringLiteral("gpt-4"),
         8192,
         QStringLiteral("$30 / 1M"),  QStringLiteral("$60 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("图片理解"), QStringLiteral("代码"), QStringLiteral("函数调用")},
         QStringLiteral("OpenAI 旗舰模型，擅长复杂推理、长文本与多步骤任务。")},

        {QStringLiteral("OpenAI"),    QStringLiteral("openai"),
         QStringLiteral("#10a37f"),
         QStringLiteral("GPT-4o"),
         QStringLiteral("gpt-4o"),
         128000,
         QStringLiteral("$5 / 1M"),   QStringLiteral("$15 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("图片理解"), QStringLiteral("代码"), QStringLiteral("函数调用"), QStringLiteral("流式")},
         QStringLiteral("OpenAI 多模态旗舰，速度更快、价格更低，支持图文输入。")},

        {QStringLiteral("OpenAI"),    QStringLiteral("openai"),
         QStringLiteral("#10a37f"),
         QStringLiteral("GPT-4o mini"),
         QStringLiteral("gpt-4o-mini"),
         128000,
         QStringLiteral("$0.15 / 1M"),QStringLiteral("$0.60 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("代码"), QStringLiteral("流式")},
         QStringLiteral("轻量高效的小模型，适合高并发、低成本的日常任务。")},

        {QStringLiteral("Anthropic"), QStringLiteral("anthropic"),
         QStringLiteral("#d97757"),
         QStringLiteral("Claude 3.5 Sonnet"),
         QStringLiteral("claude-3-5-sonnet"),
         200000,
         QStringLiteral("$3 / 1M"),   QStringLiteral("$15 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("代码"), QStringLiteral("函数调用"), QStringLiteral("流式")},
         QStringLiteral("Anthropic 对话模型，长上下文与安全性见长，擅长代码与写作。")},

        {QStringLiteral("Anthropic"), QStringLiteral("anthropic"),
         QStringLiteral("#d97757"),
         QStringLiteral("Claude 3 Opus"),
         QStringLiteral("claude-3-opus"),
         200000,
         QStringLiteral("$15 / 1M"),  QStringLiteral("$75 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("代码"), QStringLiteral("函数调用"), QStringLiteral("流式")},
         QStringLiteral("Anthropic 旗舰模型，深度推理与复杂分析能力突出。")},

        {QStringLiteral("Google"),    QStringLiteral("google"),
         QStringLiteral("#4285f4"),
         QStringLiteral("Gemini 1.5 Pro"),
         QStringLiteral("gemini-1.5-pro"),
         1000000,
         QStringLiteral("$1.25 / 1M"),QStringLiteral("$5 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("图片理解"), QStringLiteral("代码"), QStringLiteral("长上下文"), QStringLiteral("流式")},
         QStringLiteral("Google 多模态模型，支持百万级 Token 上下文窗口。")},

        {QStringLiteral("智谱"),      QStringLiteral("zhipu"),
         QStringLiteral("#818cf8"),
         QStringLiteral("GLM-4"),
         QStringLiteral("glm-4"),
         128000,
         QStringLiteral("¥40 / 1M"),  QStringLiteral("¥40 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("代码"), QStringLiteral("函数调用"), QStringLiteral("流式")},
         QStringLiteral("智谱 AI 通用大模型，中文表现优秀，支持函数调用与检索增强。")},

        {QStringLiteral("阿里"),      QStringLiteral("alibaba"),
         QStringLiteral("#6366f1"),
         QStringLiteral("Qwen-Max"),
         QStringLiteral("qwen-max"),
         28672,
         QStringLiteral("¥20 / 1M"),  QStringLiteral("¥60 / 1M"),
         {QStringLiteral("文本生成"), QStringLiteral("代码"), QStringLiteral("函数调用"), QStringLiteral("流式")},
         QStringLiteral("通义千问旗舰模型，中文理解与业务场景适配能力强。")},
    };
    return models;
}

// 提供商筛选 chip：序号 → 提供商展示名（空 = 全部）
QString providerFilterFor(int chipId)
{
    switch (chipId) {
    case 0: return QString();           // 全部
    case 1: return QStringLiteral("OpenAI");
    case 2: return QStringLiteral("Anthropic");
    case 3: return QStringLiteral("Google");
    case 4: return QStringLiteral("智谱");
    case 5: return QStringLiteral("阿里");
    }
    return QString();
}

// 当前已配置的提供商展示名
QString configuredProviderName()
{
    const QString key = ConfigManager::instance().providerConfig().provider.toLower();
    if (key == "openai")    return QStringLiteral("OpenAI");
    if (key == "anthropic") return QStringLiteral("Anthropic");
    if (key == "google")    return QStringLiteral("Google");
    if (key == "custom")    return QStringLiteral("自定义");
    return key.isEmpty() ? QStringLiteral("未配置") : key;
}

bool isModelConnected(const ModelSpec& m)
{
    const QString key = ConfigManager::instance().providerConfig().provider.toLower();
    if (key == "custom")
        return (m.providerKey == QStringLiteral("zhipu") || m.providerKey == QStringLiteral("alibaba"));
    return (m.providerKey == key);
}

} // namespace

// ============================================================
//  ModelCard — 单个模型卡片
// ============================================================
namespace {

class ModelCard : public QFrame
{
public:
    struct Data {
        QString provider;
        QString providerColor;
        QString name;
        QString version;
        bool connected;
        QString desc;
        QStringList capabilities;
        QString contextLen;
        QString inputPrice;
        QString outputPrice;
    };

    explicit ModelCard(const Data& d, BasePage* page)
    {
        setObjectName("Card");
        setStyleSheet(QStringLiteral(
            "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }"
            "QFrame#Card:hover { border-color: #3f3f46; }")
            .arg(Brand::Card, Brand::Border));

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(12);

        // 顶部行：提供商色块 + 提供商名 ... 状态指示器
        auto* topRow = new QHBoxLayout;
        topRow->setSpacing(8);
        auto* colorBlock = new QLabel;
        colorBlock->setFixedSize(10, 10);
        colorBlock->setStyleSheet(QStringLiteral(
            "QLabel { background-color: %1; border-radius: 5px; }").arg(d.providerColor));
        topRow->addWidget(colorBlock);

        auto* providerLbl = new QLabel(d.provider);
        providerLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; font-weight: 600; }").arg(Brand::MutedForeground));
        topRow->addWidget(providerLbl);
        topRow->addStretch();

        const QString statusColor = d.connected ? QStringLiteral("#22c55e") : Brand::MutedForeground;
        auto* dot = new QLabel;
        dot->setFixedSize(8, 8);
        dot->setStyleSheet(QStringLiteral(
            "QLabel { background-color: %1; border-radius: 4px; }").arg(statusColor));
        topRow->addWidget(dot);
        auto* statusLbl = new QLabel(d.connected ? QStringLiteral("已连接") : QStringLiteral("未连接"));
        statusLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; }").arg(statusColor));
        topRow->addWidget(statusLbl);
        layout->addLayout(topRow);

        // 模型名称 + 版本
        auto* nameRow = new QHBoxLayout;
        nameRow->setSpacing(8);
        auto* nameLbl = new QLabel(d.name);
        nameLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 17px; font-weight: 700; }").arg(Brand::Foreground));
        nameRow->addWidget(nameLbl);
        nameRow->addStretch();
        auto* verLbl = new QLabel(d.version);
        verLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; font-family: monospace; }").arg(Brand::MutedForeground));
        nameRow->addWidget(verLbl, 0, Qt::AlignVCenter);
        layout->addLayout(nameRow);

        // 描述
        auto* descLbl = new QLabel(d.desc);
        descLbl->setWordWrap(true);
        descLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 13px; }").arg(Brand::MutedForeground));
        layout->addWidget(descLbl);

        // 能力标签 pills
        auto* capRow = new QHBoxLayout;
        capRow->setSpacing(6);
        for (const auto& c : d.capabilities) {
            capRow->addWidget(page->createTag(c));
        }
        capRow->addStretch();
        layout->addLayout(capRow);

        // 底部统计 2x2：上下文长度 / 输入价格 / 输出价格 / 能力数
        auto* statsGrid = new QGridLayout;
        statsGrid->setSpacing(8);
        auto addStat = [&statsGrid](int r, int c, const QString& label, const QString& value) {
            auto* cell = new QFrame;
            cell->setStyleSheet(QStringLiteral(
                "QFrame { background-color: %1; border-radius: 6px; }").arg(Brand::Muted));
            auto* cl = new QVBoxLayout(cell);
            cl->setContentsMargins(10, 6, 10, 6);
            cl->setSpacing(2);
            auto* l = new QLabel(label);
            l->setStyleSheet(QStringLiteral(
                "QLabel { color: %1; font-size: 11px; background: transparent; border: none; }")
                .arg(Brand::MutedForeground));
            cl->addWidget(l);
            auto* v = new QLabel(value);
            v->setStyleSheet(QStringLiteral(
                "QLabel { color: %1; font-size: 14px; font-weight: 700; "
                "font-family: monospace; background: transparent; border: none; }")
                .arg(Brand::Foreground));
            cl->addWidget(v);
            statsGrid->addWidget(cell, r, c);
        };
        addStat(0, 0, QStringLiteral("上下文长度"), d.contextLen);
        addStat(0, 1, QStringLiteral("输入价格/1M"), d.inputPrice);
        addStat(1, 0, QStringLiteral("输出价格/1M"), d.outputPrice);
        addStat(1, 1, QStringLiteral("能力数"), QString::number(d.capabilities.size()));
        for (int c = 0; c < 2; ++c)
            statsGrid->setColumnStretch(c, 1);
        layout->addLayout(statsGrid);

        // 底部操作
        auto* actionRow = new QHBoxLayout;
        actionRow->setSpacing(8);
        auto* defaultBtn = page->createPrimaryButton("设为默认");
        defaultBtn->setFixedHeight(32);
        auto* testBtn = page->createSecondaryButton("测试连接", "play");
        testBtn->setFixedHeight(32);
        auto* configBtn = page->createSecondaryButton("配置", "settings");
        configBtn->setFixedHeight(32);
        actionRow->addWidget(defaultBtn);
        actionRow->addWidget(testBtn);
        actionRow->addWidget(configBtn);
        actionRow->addStretch();
        layout->addLayout(actionRow);

        const QString modelId = d.version;
        QObject::connect(defaultBtn, &QPushButton::clicked, defaultBtn, [modelId]() {
            AppContext::instance().setCurrentModelId(modelId);
        });
        QObject::connect(testBtn, &QPushButton::clicked, testBtn, []() {});
        QObject::connect(configBtn, &QPushButton::clicked, configBtn, []() {});
    }
};

void clearGridLayout(QGridLayout* grid)
{
    if (!grid) return;
    while (grid->count()) {
        QLayoutItem* it = grid->takeAt(0);
        if (it->widget()) delete it->widget();
        delete it;
    }
}

} // namespace

// ============================================================
//  ModelHubPage
// ============================================================
ModelHubPage::ModelHubPage(QWidget* parent)
    : BasePage("模型广场", parent)
{
    buildUI();
}

void ModelHubPage::buildUI()
{
    buildHeader(contentLayout());
    buildModelGrid(contentLayout());
    buildCompareTable(contentLayout());
    contentLayout()->addStretch();
}

void ModelHubPage::buildHeader(QVBoxLayout* parent)
{
    // 标题行 + 搜索框 + 当前提供商
    auto* header = createHeaderRow("管理已接入模型，对比能力与用量");

    auto* providerInfo = new QLabel(
        QStringLiteral("当前提供商：%1").arg(configuredProviderName()));
    providerInfo->setObjectName("MonoLabel");
    providerInfo->setStyleSheet(QString("color: %1;").arg(Brand::PrimaryLight));
    header->addWidget(providerInfo);

    m_search = new QLineEdit;
    m_search->setObjectName("SearchBox");
    m_search->setPlaceholderText("搜索模型名称或能力...");
    m_search->setMinimumWidth(260);
    m_search->addAction(IconLoader::load("search", 14, Brand::MutedForeground),
                        QLineEdit::LeadingPosition);
    header->addWidget(m_search);
    parent->addLayout(header);

    // 提供商筛选 + 添加 / 刷新
    auto* filterRow = new QHBoxLayout;
    filterRow->setSpacing(8);

    auto* chipWrap = new QFrame;
    chipWrap->setObjectName("ProviderBar");
    chipWrap->setStyleSheet(QStringLiteral(
        "QFrame#ProviderBar { border: none; }"
        "QPushButton#ProviderChip { background-color: %1; border: 1px solid %2; "
        "border-radius: 16px; padding: 6px 14px; color: %3; font-size: 13px; }"
        "QPushButton#ProviderChip:hover { border-color: #3f3f46; }"
        "QPushButton#ProviderChip:checked { background-color: %4; border-color: %4; "
        "color: %5; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::Primary, Brand::PrimaryFg));

    auto* chipLayout = new QHBoxLayout(chipWrap);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    m_providerGroup = new QButtonGroup(this);
    m_providerGroup->setExclusive(true);
    const QStringList providers = {"全部", "OpenAI", "Anthropic", "Google", "智谱", "阿里"};
    for (int i = 0; i < providers.size(); ++i) {
        auto* btn = new QPushButton(providers[i]);
        btn->setObjectName("ProviderChip");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        if (i == 0) btn->setChecked(true);
        m_providerGroup->addButton(btn, i);
        chipLayout->addWidget(btn);
    }
    filterRow->addWidget(chipWrap);
    filterRow->addStretch();

    auto* refreshBtn = createSecondaryButton("刷新", "refresh-cw");
    auto* addBtn = createPrimaryButton("添加模型", "plus");
    filterRow->addWidget(refreshBtn);
    filterRow->addWidget(addBtn);

    parent->addLayout(filterRow);

    connect(addBtn, &QPushButton::clicked, this, &ModelHubPage::onAddModel);
    connect(refreshBtn, &QPushButton::clicked, this, &ModelHubPage::onRefresh);
    connect(m_providerGroup, &QButtonGroup::idClicked, this, &ModelHubPage::onProviderClicked);
    connect(m_search, &QLineEdit::textChanged, this, [this]() { rebuildModelGrid(); });
}

void ModelHubPage::buildModelGrid(QVBoxLayout* parent)
{
    m_modelGrid = new QGridLayout;
    m_modelGrid->setSpacing(16);
    for (int c = 0; c < 2; ++c)
        m_modelGrid->setColumnStretch(c, 1);
    parent->addLayout(m_modelGrid);
    rebuildModelGrid();
}

void ModelHubPage::rebuildModelGrid()
{
    clearGridLayout(m_modelGrid);

    const QString providerFilter = providerFilterFor(m_providerGroup->checkedId());
    const QString keyword = m_search ? m_search->text().trimmed().toLower() : QString();

    const auto& models = knownModels();
    int shown = 0;
    for (const auto& m : models) {
        if (!providerFilter.isEmpty() && m.provider != providerFilter) continue;
        if (!keyword.isEmpty()) {
            const QString hay = (m.name + " " + m.provider + " " + m.capabilities.join(" ")).toLower();
            if (!hay.contains(keyword)) continue;
        }

        ModelCard::Data d;
        d.provider = m.provider;
        d.providerColor = m.providerColor;
        d.name = m.name;
        d.version = m.modelId;
        d.connected = isModelConnected(m);
        d.desc = m.desc;
        d.capabilities = m.capabilities;
        d.contextLen = (m.contextLength >= 1000)
                       ? QStringLiteral("%1K").arg(m.contextLength / 1000)
                       : QString::number(m.contextLength);
        d.inputPrice = m.inputPrice;
        d.outputPrice = m.outputPrice;

        auto* card = new ModelCard(d, this);
        m_modelGrid->addWidget(card, shown / 2, shown % 2);
        ++shown;
    }

    if (shown == 0) {
        auto* empty = new QLabel(QStringLiteral("暂无符合条件的服务模型"));
        empty->setObjectName("MutedLabel");
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet("padding: 32px;");
        m_modelGrid->addWidget(empty, 0, 0, 1, 2);
    }
}

void ModelHubPage::buildCompareTable(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("模型能力对比");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("横向对比各模型关键能力指标");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    m_compare = new QTableWidget(7, 5);
    m_compare->setObjectName("CompareTable");
    m_compare->setHorizontalHeaderLabels(
        {"能力维度", "GPT-4o", "Claude 3.5 Sonnet", "Gemini 1.5 Pro", "GLM-4"});
    m_compare->verticalHeader()->setVisible(false);
    m_compare->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_compare->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_compare->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 5; ++c)
        m_compare->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_compare->setMinimumHeight(280);

    struct Row { QString dim; QStringList vals; };
    const QList<Row> rows = {
        {"最大上下文", {"128K",   "200K",   "1M",    "128K"}},
        {"输出上限",   {"16K",    "8K",     "8K",    "4K"}},
        {"函数调用",   {QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✓")}},
        {"视觉理解",   {QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✗")}},
        {"流式输出",   {QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✓")}},
        {"JSON 模式",  {QStringLiteral("✓"), QStringLiteral("✓"), QStringLiteral("✗"), QStringLiteral("✓")}},
        {"输入价格/1M",{"$5",     "$3",     "$1.25", "¥40"}},
    };

    for (int i = 0; i < rows.size(); ++i) {
        auto* dimItem = new QTableWidgetItem(rows[i].dim);
        dimItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_compare->setItem(i, 0, dimItem);

        for (int c = 0; c < 4; ++c) {
            const QString& v = rows[i].vals[c];
            auto* item = new QTableWidgetItem(v);
            item->setTextAlignment(Qt::AlignCenter);
            if (v == QStringLiteral("✓"))
                item->setForeground(QBrush(Brand::Success));
            else if (v == QStringLiteral("✗"))
                item->setForeground(QBrush(Brand::Error));
            m_compare->setItem(i, c + 1, item);
        }
    }

    cardLayout->addWidget(m_compare);
    parent->addWidget(card);
}

void ModelHubPage::onAddModel()
{
    QMessageBox::information(this, QStringLiteral("添加模型"),
        QStringLiteral("当前模型列表为内置已知模型，暂不支持自定义添加。\n"
                       "如需接入新模型，请在「设置」中配置对应的 API 提供商。"));
}

void ModelHubPage::onRefresh()
{
    rebuildModelGrid();
}

void ModelHubPage::onProviderClicked(int id)
{
    Q_UNUSED(id);
    rebuildModelGrid();
}
