// WorkflowPage.cpp — 工作流编排页面实现
// 步骤式提示词生成工作流: 选角色 → 选模板 → 填变量 → 配参数 → 生成审阅

#include "WorkflowPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/TemplateEngine.h"
#include "core/LLMClient.h"
#include "core/PromptService.h"
#include "core/ConfigManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QTextEdit>
#include <QSlider>
#include <QSpinBox>
#include <QPainter>
#include <QPainterPath>
#include <QApplication>
#include <QClipboard>
#include <QPolygon>
#include <QFont>
#include <QDateTime>
#include <QMessageBox>
#include <cmath>

// ============================================================
//  WorkflowCanvas — 画布(网格点阵 + 贝塞尔连接线 + 选中发光)
// ============================================================
WorkflowCanvas::WorkflowCanvas(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(760, 380);
    setObjectName("WorkflowCanvas");
    setStyleSheet(QString("QWidget#WorkflowCanvas { background-color: %1; "
                          "border: 1px solid %2; border-radius: 12px; }")
                  .arg(Brand::Card, Brand::Border));

    struct NodeDef {
        QString icon; QString name; QString type; QString color;
        bool selected; QRect rect;
    };
    // 5 个步骤节点
    const QList<NodeDef> defs = {
        {"user",       "选择角色",  "步骤1", "#3b82f6", false, QRect(24, 150, 140, 64)},
        {"file-text",  "选择模板",  "步骤2", "#6366f1", false, QRect(210, 150, 150, 64)},
        {"key",        "填充变量",  "步骤3", "#f59e0b", false, QRect(420, 70, 140, 64)},
        {"settings",   "配置参数",  "步骤4", "#6366f1", false, QRect(420, 240, 140, 64)},
        {"sparkles",   "生成审阅",  "步骤5", "#22c55e", true,  QRect(600, 150, 130, 64)},
    };

    for (const auto& d : defs) {
        NodeInfo info;
        info.borderColor = d.color;
        info.selected = d.selected;
        info.rect = d.rect;
        info.widget = buildNode(d.icon, d.name, d.type, d.color, d.selected, d.rect);
        m_nodes.append(info);
    }

    m_edges = {{0, 1}, {1, 2}, {1, 3}, {2, 4}, {3, 4}};
}

QFrame* WorkflowCanvas::buildNode(const QString& icon, const QString& name,
                                  const QString& type, const QString& borderColor,
                                  bool selected, const QRect& rect)
{
    auto* frame = new QFrame(this);
    frame->setObjectName("WorkflowNode");
    frame->setGeometry(rect);
    QString border = selected ? Brand::Primary : borderColor;
    frame->setStyleSheet(QString(
        "QFrame#WorkflowNode { background-color: %1; border: 2px solid %2; border-radius: 8px; }")
        .arg(Brand::Card, border));

    auto* layout = new QHBoxLayout(frame);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(8);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(icon, 18, borderColor).pixmap(18, 18));
    iconLbl->setStyleSheet("background: transparent; border: none;");
    layout->addWidget(iconLbl);

    auto* textBox = new QVBoxLayout;
    textBox->setSpacing(2);
    auto* nameLbl = new QLabel(name);
    nameLbl->setStyleSheet(
        "color: #e4e4e7; font-size: 12px; font-weight: 600; background: transparent; border: none;");
    auto* typeLbl = new QLabel(type);
    typeLbl->setStyleSheet(QString(
        "color: %1; font-size: 10px; background: transparent; border: none;").arg(borderColor));
    textBox->addWidget(nameLbl);
    textBox->addWidget(typeLbl);
    layout->addLayout(textBox);

    frame->show();
    return frame;
}

void WorkflowCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 背景
    p.fillRect(rect(), QColor(Brand::Card));

    // 网格点阵
    p.setBrush(QColor(Brand::Border));
    p.setPen(Qt::NoPen);
    const int step = 24;
    for (int x = step; x < width(); x += step) {
        for (int y = step; y < height(); y += step) {
            p.drawEllipse(QPointF(x, y), 1.3, 1.3);
        }
    }

    // 选中节点发光
    for (const auto& n : m_nodes) {
        if (!n.selected) continue;
        QRect glow = n.rect.adjusted(-6, -6, 6, 6);
        p.setBrush(QColor(129, 140, 248, 45));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(glow, 12, 12);
    }

    // 节点连接线 (贝塞尔曲线 + 箭头)
    for (const auto& e : m_edges) {
        if (e.from < 0 || e.from >= m_nodes.size()) continue;
        if (e.to < 0 || e.to >= m_nodes.size()) continue;
        const QRect& src = m_nodes[e.from].rect;
        const QRect& dst = m_nodes[e.to].rect;

        QPointF p0(src.right(), src.center().y());
        QPointF p3(dst.left(), dst.center().y());
        qreal dx = (p3.x() - p0.x()) / 2.0;
        QPointF p1(p0.x() + dx, p0.y());
        QPointF p2(p3.x() - dx, p3.y());

        QPainterPath path;
        path.moveTo(p0);
        path.cubicTo(p1, p2, p3);
        p.setPen(QPen(QColor(Brand::MutedForeground), 2));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);

        // 箭头 (切线方向 = p3 - p2)
        QPointF dir = p3 - p2;
        qreal len = std::sqrt(dir.x() * dir.x() + dir.y() * dir.y());
        if (len > 0.001) {
            QPointF unit(dir.x() / len, dir.y() / len);
            QPointF perp(-unit.y(), unit.x());
            qreal s = 7.0;
            QPolygonF arrow;
            arrow << p3
                  << (p3 - unit * s + perp * (s * 0.5))
                  << (p3 - unit * s - perp * (s * 0.5));
            p.setBrush(QColor(Brand::MutedForeground));
            p.setPen(Qt::NoPen);
            p.drawPolygon(arrow);
        }
    }
}

// ============================================================
//  WorkflowPage
// ============================================================
WorkflowPage::WorkflowPage(QWidget* parent)
    : BasePage("工作流编排", parent)
{
    buildUI();
}

void WorkflowPage::buildUI()
{
    buildTopBar();
    buildMainArea();
    buildLogBar();
    contentLayout()->addStretch();
}

// ============================================================
//  顶部工具条
// ============================================================
void WorkflowPage::buildTopBar()
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* prefix = new QLabel("工作流:");
    prefix->setObjectName("MutedLabel");

    m_nameEdit = new QLineEdit("提示词生成工作流");
    m_nameEdit->setObjectName("WorkflowName");
    m_nameEdit->setMinimumHeight(38);
    m_nameEdit->setStyleSheet(QString(
        "QLineEdit#WorkflowName { background-color: transparent; border: 1px solid %1; "
        "border-radius: 8px; padding: 0 12px; color: %2; font-size: 16px; font-weight: 600; }"
        "QLineEdit#WorkflowName:focus { border: 1px solid %3; }")
        .arg(Brand::Border, Brand::Foreground, Brand::Primary));
    m_nameEdit->setMaximumWidth(360);

    bar->addWidget(prefix);
    bar->addWidget(m_nameEdit);
    bar->addStretch();

    auto* runBtn = createSecondaryButton("运行测试", "play");
    auto* saveBtn = createPrimaryButton("保存", "save");
    auto* publishBtn = createSecondaryButton("发布", "upload");

    bar->addWidget(runBtn);
    bar->addWidget(saveBtn);
    bar->addWidget(publishBtn);

    contentLayout()->addLayout(bar);

    connect(runBtn, &QPushButton::clicked, this, &WorkflowPage::onRunTest);
    connect(saveBtn, &QPushButton::clicked, this, &WorkflowPage::onSave);
    connect(publishBtn, &QPushButton::clicked, this, &WorkflowPage::onPublish);
}

// ============================================================
//  三栏主区
// ============================================================
void WorkflowPage::buildMainArea()
{
    auto* row = new QHBoxLayout;
    row->setSpacing(16);

    buildNodePanel(row);

    // 中间画布 (flex 1)
    auto* canvasCard = new QFrame;
    canvasCard->setObjectName("Card");
    canvasCard->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));
    auto* canvasLayout = new QVBoxLayout(canvasCard);
    canvasLayout->setContentsMargins(12, 12, 12, 12);
    canvasLayout->setSpacing(8);

    auto* canvasTitleRow = new QHBoxLayout;
    auto* canvasTitle = new QLabel("流程画布");
    canvasTitle->setObjectName("SectionHeader");
    auto* canvasHint = new QLabel("选角色 → 选模板 → 填变量 → 配参数 → 生成审阅");
    canvasHint->setObjectName("MutedLabel");
    canvasTitleRow->addWidget(canvasTitle);
    canvasTitleRow->addWidget(canvasHint);
    canvasTitleRow->addStretch();
    auto* fitBtn = createSecondaryButton("适应窗口", "grid");
    canvasTitleRow->addWidget(fitBtn);
    canvasLayout->addLayout(canvasTitleRow);

    auto* canvas = new WorkflowCanvas;
    canvasLayout->addWidget(canvas, 1);

    row->addWidget(canvasCard, 1);

    buildPropertyPanel(row);

    contentLayout()->addLayout(row, 1);
}

// ============================================================
//  左侧面板 (固定宽 200px) — 角色与模板选择
// ============================================================
void WorkflowPage::buildNodePanel(QHBoxLayout* root)
{
    auto* panel = new QFrame;
    panel->setFixedWidth(200);
    panel->setObjectName("Card");
    panel->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(12, 12, 12, 12);
    panelLayout->setSpacing(12);

    auto* panelTitle = new QLabel("步骤选择");
    panelTitle->setObjectName("SectionHeader");
    panelLayout->addWidget(panelTitle);

    // ---- 步骤1: 角色 ----
    auto* roleTitle = new QLabel("1. 选择角色");
    roleTitle->setStyleSheet(QString(
        "color: #3b82f6; font-size: 11px; font-weight: 600; "
        "background: transparent; border: none; padding-top: 4px;"));
    panelLayout->addWidget(roleTitle);

    QList<Role> roles = DatabaseManager::instance().allRoles();
    if (roles.isEmpty()) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无角色"));
        emptyLbl->setObjectName("MutedLabel");
        emptyLbl->setStyleSheet("background: transparent; border: none; font-size: 12px;");
        panelLayout->addWidget(emptyLbl);
    } else {
        int roleMax = qMin(5, roles.size());
        for (int i = 0; i < roleMax; ++i) {
            const Role& r = roles[i];
            auto* item = new QFrame;
            item->setObjectName("NodeItem");
            item->setStyleSheet(QString(
                "QFrame#NodeItem { background-color: %1; border: 1px solid %2; "
                "border-radius: 6px; }"
                "QFrame#NodeItem:hover { border: 1px solid %3; background-color: %4; }")
                .arg(Brand::Muted, Brand::Border, Brand::Primary, Brand::Popover));
            auto* itemLayout = new QHBoxLayout(item);
            itemLayout->setContentsMargins(8, 6, 8, 6);
            itemLayout->setSpacing(8);

            auto* ic = new QLabel;
            ic->setPixmap(IconLoader::load("user", 14, "#3b82f6").pixmap(14, 14));
            ic->setStyleSheet("background: transparent; border: none;");
            auto* nm = new QLabel(r.name);
            nm->setStyleSheet("color: #e4e4e7; font-size: 12px; background: transparent; border: none;");
            itemLayout->addWidget(ic);
            itemLayout->addWidget(nm);
            itemLayout->addStretch();
            item->setCursor(Qt::PointingHandCursor);
            item->setProperty("roleIdx", i);
            panelLayout->addWidget(item);
        }
    }

    // ---- 步骤2: 模板 ----
    auto* tplTitle = new QLabel("2. 选择模板");
    tplTitle->setStyleSheet(QString(
        "color: #6366f1; font-size: 11px; font-weight: 600; "
        "background: transparent; border: none; padding-top: 4px;"));
    panelLayout->addWidget(tplTitle);

    QList<Template> templates = DatabaseManager::instance().allTemplates();
    if (templates.isEmpty()) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无模板"));
        emptyLbl->setObjectName("MutedLabel");
        emptyLbl->setStyleSheet("background: transparent; border: none; font-size: 12px;");
        panelLayout->addWidget(emptyLbl);
    } else {
        int tplMax = qMin(5, templates.size());
        for (int i = 0; i < tplMax; ++i) {
            const Template& t = templates[i];
            auto* item = new QFrame;
            item->setObjectName("NodeItem");
            item->setStyleSheet(QString(
                "QFrame#NodeItem { background-color: %1; border: 1px solid %2; "
                "border-radius: 6px; }"
                "QFrame#NodeItem:hover { border: 1px solid %3; background-color: %4; }")
                .arg(Brand::Muted, Brand::Border, Brand::Primary, Brand::Popover));
            auto* itemLayout = new QHBoxLayout(item);
            itemLayout->setContentsMargins(8, 6, 8, 6);
            itemLayout->setSpacing(8);

            auto* ic = new QLabel;
            ic->setPixmap(IconLoader::load("file-text", 14, "#6366f1").pixmap(14, 14));
            ic->setStyleSheet("background: transparent; border: none;");
            auto* nm = new QLabel(t.name);
            nm->setStyleSheet("color: #e4e4e7; font-size: 12px; background: transparent; border: none;");
            itemLayout->addWidget(ic);
            itemLayout->addWidget(nm);
            itemLayout->addStretch();
            item->setCursor(Qt::PointingHandCursor);
            panelLayout->addWidget(item);
        }
    }

    panelLayout->addStretch();
    root->addWidget(panel);
}

// ============================================================
//  右侧属性面板 (固定宽 280px) — 配置参数 + 生成输出
// ============================================================
void WorkflowPage::buildPropertyPanel(QHBoxLayout* root)
{
    auto* panel = new QFrame;
    panel->setFixedWidth(280);
    panel->setObjectName("Card");
    panel->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(16, 16, 16, 16);
    panelLayout->setSpacing(12);

    // 头部
    auto* headerRow = new QHBoxLayout;
    headerRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("sparkles", 18, Brand::Primary).pixmap(18, 18));
    auto* headerTitle = new QLabel("生成配置");
    headerTitle->setObjectName("SectionHeader");
    headerRow->addWidget(iconLbl);
    headerRow->addWidget(headerTitle);
    headerRow->addStretch();
    panelLayout->addLayout(headerRow);

    // ---- 步骤1: 角色选择 ----
    auto* roleLabel = new QLabel("1. 角色");
    roleLabel->setObjectName("MutedLabel");
    panelLayout->addWidget(roleLabel);
    m_roleCombo = new QComboBox;
    m_roleCombo->setMinimumHeight(34);
    m_roleCombo->setStyleSheet(QString(
        "QComboBox { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 0 10px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    QList<Role> roles = DatabaseManager::instance().allRoles();
    if (roles.isEmpty()) {
        m_roleCombo->addItem(QStringLiteral("暂无角色"), QString());
    } else {
        for (const auto& r : roles) {
            m_roleCombo->addItem(r.name, r.id);
        }
    }
    panelLayout->addWidget(m_roleCombo);

    // ---- 步骤2: 模板选择 ----
    auto* tplLabel = new QLabel("2. 模板");
    tplLabel->setObjectName("MutedLabel");
    panelLayout->addWidget(tplLabel);
    m_templateCombo = new QComboBox;
    m_templateCombo->setMinimumHeight(34);
    m_templateCombo->setStyleSheet(QString(
        "QComboBox { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 0 10px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    QList<Template> templates = DatabaseManager::instance().allTemplates();
    if (templates.isEmpty()) {
        m_templateCombo->addItem(QStringLiteral("暂无模板"), QString());
    } else {
        for (const auto& t : templates) {
            m_templateCombo->addItem(t.name, t.id);
        }
    }
    panelLayout->addWidget(m_templateCombo);

    // ---- 步骤3: 系统提示词 (来自角色) ----
    auto* promptLabel = new QLabel("3. 系统提示词");
    promptLabel->setObjectName("MutedLabel");
    panelLayout->addWidget(promptLabel);
    m_promptEdit = new QTextEdit;
    m_promptEdit->setMaximumHeight(80);
    // 如果有角色，使用第一个角色的 systemPrompt
    if (!roles.isEmpty()) {
        m_promptEdit->setPlainText(roles[0].systemPrompt);
    } else {
        m_promptEdit->setPlainText(QStringLiteral("请选择一个角色以加载系统提示词。"));
    }
    m_promptEdit->setStyleSheet(QString(
        "QTextEdit { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 6px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    panelLayout->addWidget(m_promptEdit);

    // ---- 步骤4: 模型选择 ----
    auto* modelLabel = new QLabel("4. 模型");
    modelLabel->setObjectName("MutedLabel");
    panelLayout->addWidget(modelLabel);
    m_modelCombo = new QComboBox;
    m_modelCombo->setMinimumHeight(34);
    // 已知模型列表
    const QStringList knownModels = {
        "GPT-4", "GPT-4o", "GPT-4o-mini",
        "Claude-3.5-Sonnet", "Claude-3-Opus",
        "Gemini-1.5-Pro", "GLM-4", "Qwen-Max"
    };
    for (const auto& m : knownModels) {
        m_modelCombo->addItem(m);
    }
    // 如果 ConfigManager 有默认模型，选中它
    QString defaultModel = ConfigManager::instance().providerConfig().defaultModel;
    if (!defaultModel.isEmpty()) {
        int idx = m_modelCombo->findText(defaultModel, Qt::MatchContains);
        if (idx >= 0) m_modelCombo->setCurrentIndex(idx);
    }
    m_modelCombo->setStyleSheet(QString(
        "QComboBox { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 0 10px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    panelLayout->addWidget(m_modelCombo);

    // 温度滑块
    auto* tempRow = new QHBoxLayout;
    tempRow->setSpacing(8);
    auto* tempLabel = new QLabel("温度");
    tempLabel->setObjectName("MutedLabel");
    m_tempValue = new QLabel("0.7");
    m_tempValue->setObjectName("MonoLabel");
    m_tempValue->setStyleSheet(QString("color: %1;").arg(Brand::PrimaryLight));
    tempRow->addWidget(tempLabel);
    tempRow->addStretch();
    tempRow->addWidget(m_tempValue);
    panelLayout->addLayout(tempRow);

    m_tempSlider = new QSlider(Qt::Horizontal);
    m_tempSlider->setRange(0, 100);
    m_tempSlider->setValue(70);
    m_tempSlider->setStyleSheet(QString(
        "QSlider::groove:horizontal { background: %1; height: 4px; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: %2; width: 14px; height: 14px; "
        "margin: -5px 0; border-radius: 7px; }"
        "QSlider::sub-page:horizontal { background: %2; border-radius: 2px; }")
        .arg(Brand::Border, Brand::Primary));
    panelLayout->addWidget(m_tempSlider);
    connect(m_tempSlider, &QSlider::valueChanged, this, [this](int v) {
        m_tempValue->setText(QString::number(v / 100.0, 'f', 1));
    });

    // MaxToken
    auto* tokenRow = new QHBoxLayout;
    tokenRow->setSpacing(8);
    auto* tokenLabel = new QLabel("Max Tokens");
    tokenLabel->setObjectName("MutedLabel");
    tokenRow->addWidget(tokenLabel);
    tokenRow->addStretch();
    m_tokenSpin = new QSpinBox;
    m_tokenSpin->setRange(1, 32768);
    m_tokenSpin->setValue(2048);
    m_tokenSpin->setFixedWidth(110);
    m_tokenSpin->setStyleSheet(QString(
        "QSpinBox { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 0 8px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    tokenRow->addWidget(m_tokenSpin);
    panelLayout->addLayout(tokenRow);

    // ---- 步骤5: 生成输出区 ----
    auto* outputLabel = new QLabel("5. 生成结果");
    outputLabel->setObjectName("MutedLabel");
    panelLayout->addWidget(outputLabel);
    m_outputEdit = new QTextEdit;
    m_outputEdit->setReadOnly(true);
    m_outputEdit->setMaximumHeight(120);
    m_outputEdit->setPlaceholderText(QStringLiteral("点击「运行测试」生成结果..."));
    m_outputEdit->setStyleSheet(QString(
        "QTextEdit { background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 6px; color: %3; }").arg(Brand::Popover, Brand::Border, Brand::Foreground));
    panelLayout->addWidget(m_outputEdit);

    // 角色选择变化 → 更新系统提示词
    connect(m_roleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, roles](int idx) {
        if (idx >= 0 && idx < roles.size()) {
            m_promptEdit->setPlainText(roles[idx].systemPrompt);
        }
    });

    // 模板选择变化 → 提取变量并提示
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, templates](int idx) {
        if (idx >= 0 && idx < templates.size()) {
            // 使用 TemplateEngine 提取变量
            QStringList vars = TemplateEngine::extractVariables(templates[idx].content);
            if (vars.isEmpty()) {
                m_outputEdit->setPlaceholderText(
                    QStringLiteral("该模板无变量。点击「运行测试」生成结果..."));
            } else {
                m_outputEdit->setPlaceholderText(
                    QString("模板变量: %1\n点击「运行测试」生成结果...").arg(vars.join(", ")));
            }
        }
    });

    panelLayout->addStretch();

    // 底部操作按钮
    auto* footRow = new QHBoxLayout;
    footRow->setSpacing(8);
    auto* delBtn = createSecondaryButton("清空", "trash-2");
    delBtn->setStyleSheet(QString(
        "QPushButton { background-color: transparent; border: 1px solid %1; "
        "border-radius: 8px; padding: 6px 12px; color: #ef4444; }").arg(Brand::Border));
    auto* copyBtn = createSecondaryButton("复制结果", "copy");
    footRow->addWidget(delBtn);
    footRow->addWidget(copyBtn);
    footRow->addStretch();
    panelLayout->addLayout(footRow);

    // 清空输出
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        m_outputEdit->clear();
    });

    // 复制结果到剪贴板
    connect(copyBtn, &QPushButton::clicked, this, [this]() {
        QString text = m_outputEdit->toPlainText();
        if (!text.isEmpty()) {
            QApplication::clipboard()->setText(text);
        }
    });

    root->addWidget(panel);
}

// ============================================================
//  底部执行日志条 (可折叠)
// ============================================================
void WorkflowPage::buildLogBar()
{
    auto* logCard = new QFrame;
    logCard->setObjectName("Card");
    logCard->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(16, 12, 16, 12);
    logLayout->setSpacing(8);

    // 头部: 标题 + 折叠按钮
    auto* headRow = new QHBoxLayout;
    headRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("terminal", 16, Brand::Primary).pixmap(16, 16));
    auto* title = new QLabel("执行日志");
    title->setObjectName("SectionHeader");
    m_logCount = new QLabel("0 条记录");
    m_logCount->setObjectName("MutedLabel");
    headRow->addWidget(iconLbl);
    headRow->addWidget(title);
    headRow->addWidget(m_logCount);
    headRow->addStretch();

    auto* collapseBtn = new QPushButton;
    collapseBtn->setObjectName("IconButton");
    collapseBtn->setIcon(IconLoader::load("chevron-down", 14, Brand::MutedForeground));
    collapseBtn->setFixedSize(28, 28);
    collapseBtn->setCursor(Qt::PointingHandCursor);
    collapseBtn->setToolTip("折叠/展开");
    headRow->addWidget(collapseBtn);
    logLayout->addLayout(headRow);

    // 日志内容容器
    m_logContent = new QWidget;
    auto* logContentLayout = new QVBoxLayout(m_logContent);
    logContentLayout->setContentsMargins(0, 0, 0, 0);
    logContentLayout->setSpacing(6);

    logLayout->addWidget(m_logContent);

    contentLayout()->addWidget(logCard);

    connect(collapseBtn, &QPushButton::clicked, this, &WorkflowPage::onToggleLog);

    // 连接 LLMClient 信号
    connect(&LLMClient::instance(), &LLMClient::generationStarted, this, [this]() {
        addLogEntry("INFO", QStringLiteral("开始生成，调用 LLM..."), "#3b82f6");
    });
    connect(&LLMClient::instance(), &LLMClient::chunkReceived, this, [this](const QString& chunk) {
        // 追加到输出区
        m_outputEdit->moveCursor(QTextCursor::End);
        m_outputEdit->insertPlainText(chunk);
    });
    connect(&LLMClient::instance(), &LLMClient::generationFinished, this, [this](const GenerationResult& result) {
        if (result.success) {
            addLogEntry("SUCCESS",
                QString("生成完成，输出 %1 tokens，耗时 %2 ms")
                    .arg(result.outputTokens).arg(result.durationMs),
                "#22c55e");
            // 如果输出区为空（非流式），直接设置完整输出
            if (m_outputEdit->toPlainText().isEmpty()) {
                m_outputEdit->setPlainText(result.output);
            }
        } else {
            addLogEntry("ERROR",
                QString("生成失败: %1").arg(result.errorMessage), "#ef4444");
        }
    });
    connect(&LLMClient::instance(), &LLMClient::generationFailed, this, [this](const QString& error) {
        addLogEntry("ERROR", QString("生成失败: %1").arg(error), "#ef4444");
    });
}

// ============================================================
//  添加日志条目
// ============================================================
void WorkflowPage::addLogEntry(const QString& level, const QString& msg, const QString& color)
{
    if (!m_logContent) return;

    auto* logContentLayout = qobject_cast<QVBoxLayout*>(m_logContent->layout());
    if (!logContentLayout) return;

    auto* line = new QHBoxLayout;
    line->setSpacing(8);

    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");
    auto* timeLbl = new QLabel("[" + timeStr + "]");
    QFont monoFont;
    QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
    for (auto& f : monoFamilies) f = f.trimmed();
    monoFont.setFamilies(monoFamilies);
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setPointSize(10);
    timeLbl->setFont(monoFont);
    timeLbl->setStyleSheet(QString("color: %1;").arg(Brand::MutedForeground));

    auto* levelLbl = new QLabel(level);
    levelLbl->setStyleSheet(QString(
        "background-color: %1; color: #ffffff; border-radius: 4px; "
        "padding: 1px 6px; font-size: 10px; font-weight: 600;").arg(color));

    auto* msgLbl = new QLabel(msg);
    msgLbl->setStyleSheet("color: #e4e4e7; font-size: 12px;");
    msgLbl->setWordWrap(true);

    line->addWidget(timeLbl);
    line->addWidget(levelLbl);
    line->addWidget(msgLbl, 1);
    logContentLayout->addLayout(line);

    // 更新计数
    if (m_logCount) {
        int count = logContentLayout->count();
        m_logCount->setText(QString::number(count) + " 条记录");
    }
}

// ============================================================
//  槽函数
// ============================================================
void WorkflowPage::onRunTest()
{
    // 检查 LLM 是否配置
    if (!LLMClient::instance().isConfigured()) {
        addLogEntry("WARNING", QStringLiteral("LLM 未配置，请先在设置中配置 API Key 和 Base URL"), "#f59e0b");
        QMessageBox::warning(this, QStringLiteral("未配置"),
            QStringLiteral("LLM 客户端未配置。\n请先在设置页面配置 API Key 和 Base URL。"));
        return;
    }

    // 获取选中的角色和模板
    QString roleId = m_roleCombo ? m_roleCombo->currentData().toString() : QString();
    QString templateId = m_templateCombo ? m_templateCombo->currentData().toString() : QString();

    // 构建系统提示词
    QString systemPrompt;
    if (m_promptEdit) {
        systemPrompt = m_promptEdit->toPlainText();
    }
    if (systemPrompt.isEmpty()) {
        systemPrompt = QStringLiteral("你是一位专业的 AI 助手。");
    }

    // 构建用户输入 (来自模板内容或工作流名称)
    QString userInput;
    if (!templateId.isEmpty()) {
        Template t;
        QList<Template> templates = DatabaseManager::instance().allTemplates();
        for (const auto& tpl : templates) {
            if (tpl.id == templateId) { t = tpl; break; }
        }
        if (!t.content.isEmpty()) {
            // 提取变量并提示用户
            QStringList vars = TemplateEngine::extractVariables(t.content);
            if (!vars.isEmpty()) {
                userInput = t.content;
                // 用默认值替换变量
                for (const auto& var : vars) {
                    userInput.replace("{{" + var + "}}", QStringLiteral("[请输入") + var + "]");
                }
            } else {
                userInput = t.content;
            }
        }
    }
    if (userInput.isEmpty()) {
        userInput = m_nameEdit ? m_nameEdit->text() : QStringLiteral("请生成一段提示词。");
    }

    // 构建 GenerationRequest
    GenerationRequest req;
    req.model = m_modelCombo ? m_modelCombo->currentText() : "GPT-4";
    req.temperature = m_tempSlider ? m_tempSlider->value() / 100.0 : 0.7;
    req.maxTokens = m_tokenSpin ? m_tokenSpin->value() : 2048;
    req.stream = ConfigManager::instance().advanced().streaming;

    ChatMessage sysMsg;
    sysMsg.role = "system";
    sysMsg.content = systemPrompt;
    req.messages.append(sysMsg);

    ChatMessage userMsg;
    userMsg.role = "user";
    userMsg.content = userInput;
    req.messages.append(userMsg);

    // 清空输出区
    if (m_outputEdit) {
        m_outputEdit->clear();
    }

    addLogEntry("INFO",
        QString("开始生成 | 模型: %1 | 温度: %2 | MaxTokens: %3")
            .arg(req.model).arg(req.temperature, 0, 'f', 1).arg(req.maxTokens),
        "#3b82f6");

    // 调用 LLMClient 异步生成
    LLMClient::instance().generateAsync(req);
}

void WorkflowPage::onSave()
{
    QString output = m_outputEdit ? m_outputEdit->toPlainText() : QString();

    if (output.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("无内容"),
            QStringLiteral("请先运行测试生成结果，再保存。"));
        return;
    }

    // 创建新提示词
    Prompt p;
    p.title = m_nameEdit ? m_nameEdit->text() : QStringLiteral("工作流生成提示词");
    p.content = output;
    p.description = QStringLiteral("由工作流编排生成");

    // 设置角色
    QString roleId = m_roleCombo ? m_roleCombo->currentData().toString() : QString();
    if (!roleId.isEmpty()) {
        p.roleId = roleId;
    }

    // 设置模型
    p.modelId = m_modelCombo ? m_modelCombo->currentText() : QString();
    p.temperature = m_tempSlider ? m_tempSlider->value() / 100.0 : 0.7;
    p.maxTokens = m_tokenSpin ? m_tokenSpin->value() : 2048;
    p.type = PromptType::Text;
    p.status = PromptStatus::Draft;
    p.createdAt = QDateTime::currentDateTime();
    p.updatedAt = QDateTime::currentDateTime();

    // 保存
    if (PromptService::instance().savePrompt(p)) {
        addLogEntry("SUCCESS",
            QString("提示词已保存: %1 (ID: %2)").arg(p.title, p.id), "#22c55e");
        QMessageBox::information(this, QStringLiteral("保存成功"),
            QString("提示词已保存: %1").arg(p.title));
    } else {
        addLogEntry("ERROR", QStringLiteral("保存失败"), "#ef4444");
        QMessageBox::warning(this, QStringLiteral("保存失败"),
            QStringLiteral("提示词保存失败，请重试。"));
    }
}

void WorkflowPage::onPublish()
{
    QString output = m_outputEdit ? m_outputEdit->toPlainText() : QString();

    if (output.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("无内容"),
            QStringLiteral("请先生成并保存结果，再发布。"));
        return;
    }

    // 创建并发布提示词 (状态为 Active)
    Prompt p;
    p.title = m_nameEdit ? m_nameEdit->text() : QStringLiteral("工作流生成提示词");
    p.content = output;
    p.description = QStringLiteral("由工作流编排生成并发布");
    p.modelId = m_modelCombo ? m_modelCombo->currentText() : QString();
    p.temperature = m_tempSlider ? m_tempSlider->value() / 100.0 : 0.7;
    p.maxTokens = m_tokenSpin ? m_tokenSpin->value() : 2048;
    p.type = PromptType::Text;
    p.status = PromptStatus::Active;
    p.createdAt = QDateTime::currentDateTime();
    p.updatedAt = QDateTime::currentDateTime();

    if (PromptService::instance().savePrompt(p)) {
        addLogEntry("SUCCESS",
            QString("提示词已发布: %1").arg(p.title), "#22c55e");
        QMessageBox::information(this, QStringLiteral("发布成功"),
            QString("提示词已发布: %1").arg(p.title));
    } else {
        addLogEntry("ERROR", QStringLiteral("发布失败"), "#ef4444");
        QMessageBox::warning(this, QStringLiteral("发布失败"),
            QStringLiteral("提示词发布失败，请重试。"));
    }
}

void WorkflowPage::onToggleLog()
{
    m_logExpanded = !m_logExpanded;
    m_logContent->setVisible(m_logExpanded);
}
