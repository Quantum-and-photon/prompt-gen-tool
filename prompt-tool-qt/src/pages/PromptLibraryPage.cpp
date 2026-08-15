// PromptLibraryPage.cpp — 提示词广场页面实现

#include "PromptLibraryPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QLineEdit>
#include <QPushButton>
#include <QFont>
#include <QLinearGradient>
#include <QPalette>
#include <QStyle>
#include <QScrollArea>
#include <QDateTime>
#include <algorithm>

// ============================================================
//  本文件辅助
// ============================================================
namespace {
    QString typeString(PromptType t)
    {
        switch (t) {
        case PromptType::Text:     return QStringLiteral("文本");
        case PromptType::Image:    return QStringLiteral("图片");
        case PromptType::Video:    return QStringLiteral("视频");
        case PromptType::Audio:    return QStringLiteral("音频");
        case PromptType::Software: return QStringLiteral("软件");
        }
        return QStringLiteral("文本");
    }

    QString typeIcon(PromptType t)
    {
        switch (t) {
        case PromptType::Text:     return "file-text";
        case PromptType::Image:    return "image";
        case PromptType::Video:    return "video";
        case PromptType::Audio:    return "headphones";
        case PromptType::Software: return "code";
        }
        return "file-text";
    }

    QString typeColor(PromptType t)
    {
        switch (t) {
        case PromptType::Text:     return "#3b82f6";
        case PromptType::Image:    return "#8b5cf6";
        case PromptType::Video:    return "#ec4899";
        case PromptType::Audio:    return "#f59e0b";
        case PromptType::Software: return "#22c55e";
        }
        return "#3b82f6";
    }

    QString gradientA(PromptType t)
    {
        switch (t) {
        case PromptType::Text:     return "#6366f1";
        case PromptType::Image:    return "#8b5cf6";
        case PromptType::Video:    return "#ec4899";
        case PromptType::Audio:    return "#f59e0b";
        case PromptType::Software: return "#22c55e";
        }
        return "#6366f1";
    }

    QString gradientB(PromptType t)
    {
        switch (t) {
        case PromptType::Text:     return "#8b5cf6";
        case PromptType::Image:    return "#ec4899";
        case PromptType::Video:    return "#f59e0b";
        case PromptType::Audio:    return "#ef4444";
        case PromptType::Software: return "#0ea5e9";
        }
        return "#8b5cf6";
    }

    // 取角色名
    QString roleLabel(const Prompt& p)
    {
        if (p.roleId.isEmpty()) return QStringLiteral("本地");
        Role r = DatabaseManager::instance().getRole(p.roleId);
        return r.name.isEmpty() ? QStringLiteral("本地") : r.name;
    }

    QString fmtUsage(int n)
    {
        if (n >= 10000) return QString::number(n / 1000.0, 'f', 1) + "k";
        if (n >= 1000)  return QString::number(n / 1000.0, 'f', 1) + "k";
        return QString::number(n);
    }

    QString fmtScore(int s)
    {
        return (s >= 0) ? QString::number(s) : QStringLiteral("N/A");
    }
}

// ============================================================
//  PromptLibraryPage
// ============================================================

PromptLibraryPage::PromptLibraryPage(QWidget* parent)
    : BasePage("提示词广场", parent)
{
    buildUI();
}

void PromptLibraryPage::buildUI()
{
    buildHero();
    buildCategoryBar();
    buildFeaturedSection();
    buildCommunityAndSidebar();
    contentLayout()->addStretch();
}

// ============================================================
//  Hero 搜索区
// ============================================================
void PromptLibraryPage::buildHero()
{
    auto* hero = new QFrame;
    hero->setObjectName("Card");
    hero->setStyleSheet(QString(
        "QFrame#Card { background-color: qlineargradient(x1:0, y1:0, x2:1, y2:1, "
        "stop:0 #1a1a2e, stop:0.5 #14141c, stop:1 #14141c); "
        "border: 1px solid %1; border-radius: 16px; }")
        .arg(Brand::Border));
    hero->setMinimumHeight(220);

    auto* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(40, 32, 40, 32);
    heroLayout->setSpacing(16);

    // 顶行: 标语 + 发布按钮
    auto* topRow = new QHBoxLayout;
    topRow->setSpacing(12);

    int totalPrompts = DatabaseManager::instance().promptCount();
    auto* heroTitle = new QLabel(QString("探索 %1+ 提示词").arg(totalPrompts));
    heroTitle->setStyleSheet(
        "font-size: 22px; font-weight: 700; color: #e4e4e7; background: transparent; border: none;");
    topRow->addWidget(heroTitle);
    topRow->addStretch();

    auto* publishBtn = createPrimaryButton("发布提示词", "plus");
    topRow->addWidget(publishBtn);
    heroLayout->addLayout(topRow);

    heroLayout->addStretch();

    // 居中搜索框
    auto* searchWrap = new QHBoxLayout;
    searchWrap->addStretch();
    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("HeroSearch");
    m_searchEdit->setPlaceholderText("搜索提示词...");
    m_searchEdit->setMinimumHeight(48);
    m_searchEdit->setMinimumWidth(560);
    m_searchEdit->setMaximumWidth(640);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(IconLoader::load("search", 16, Brand::MutedForeground),
                            QLineEdit::LeadingPosition);
    m_searchEdit->setStyleSheet(QString(
        "QLineEdit#HeroSearch { background-color: %1; border: 1px solid %2; "
        "border-radius: 24px; padding: 0 20px; color: %3; font-size: 14px; }"
        "QLineEdit#HeroSearch:focus { border: 1px solid %4; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground, Brand::Primary));
    searchWrap->addWidget(m_searchEdit);
    searchWrap->addStretch();
    heroLayout->addLayout(searchWrap);

    // 热门搜索 pills — 从标签生成
    auto* pillsRow = new QHBoxLayout;
    pillsRow->setSpacing(8);
    pillsRow->addStretch();

    auto* hotLabel = new QLabel("热门:");
    hotLabel->setObjectName("MutedLabel");
    hotLabel->setStyleSheet("background: transparent; border: none;");
    pillsRow->addWidget(hotLabel);

    // 取前 6 个标签作为热门搜索
    QList<Tag> tags = DatabaseManager::instance().allTags();
    int pillCount = qMin(6, tags.size());
    for (int i = 0; i < pillCount; ++i) {
        auto* pill = new QPushButton(tags[i].name);
        pill->setObjectName("SecondaryButton");
        pill->setCursor(Qt::PointingHandCursor);
        pill->setStyleSheet(QString(
            "QPushButton { background-color: rgba(129,140,248,0.08); border: 1px solid %1; "
            "border-radius: 14px; padding: 4px 12px; color: %2; font-size: 12px; }"
            "QPushButton:hover { background-color: rgba(129,140,248,0.18); }")
            .arg(Brand::Border, Brand::Foreground));
        connect(pill, &QPushButton::clicked, this, [this, name = tags[i].name]() {
            m_searchEdit->setText(name);
            onSearchSubmit();
        });
        pillsRow->addWidget(pill);
    }
    pillsRow->addStretch();
    heroLayout->addLayout(pillsRow);

    contentLayout()->addWidget(hero);

    connect(publishBtn, &QPushButton::clicked, this, &PromptLibraryPage::onPublish);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &PromptLibraryPage::onSearchSubmit);
}

// ============================================================
//  分类导航栏 — 按类型筛选
// ============================================================
void PromptLibraryPage::buildCategoryBar()
{
    auto* navFrame = new QFrame;
    navFrame->setObjectName("Card");
    navFrame->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* navLayout = new QHBoxLayout(navFrame);
    navLayout->setContentsMargins(12, 8, 12, 8);
    navLayout->setSpacing(6);

    // 分类: 全部 / 文本 / 图片 / 视频 / 音频 / 软件
    const QStringList categories = {
        "全部", "文本", "图片", "视频", "音频", "软件"
    };
    for (int i = 0; i < categories.size(); ++i) {
        auto* btn = new QPushButton(categories[i]);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setProperty("catIndex", i);
        if (i == m_selectedCategory) {
            btn->setObjectName("PrimaryButton");
        } else {
            btn->setObjectName("SecondaryButton");
            btn->setStyleSheet(QString(
                "QPushButton { background-color: transparent; border: 1px solid %1; "
                "border-radius: 8px; padding: 6px 14px; color: %2; font-size: 13px; }"
                "QPushButton:hover { background-color: %3; }")
                .arg(Brand::Border, Brand::Foreground, Brand::Muted));
        }
        navLayout->addWidget(btn);
        m_categoryButtons.append(btn);
        connect(btn, &QPushButton::clicked, this, &PromptLibraryPage::onCategoryClicked);
    }
    navLayout->addStretch();
    contentLayout()->addWidget(navFrame);
}

// ============================================================
//  精选推荐区 — 使用次数最高的 3 个提示词
// ============================================================
void PromptLibraryPage::buildFeaturedSection()
{
    // 区块标题
    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* icon = new QLabel;
    icon->setPixmap(IconLoader::load("sparkles", 16, "#f59e0b").pixmap(16, 16));
    auto* title = new QLabel("精选推荐");
    title->setObjectName("SectionHeader");
    auto* sub = new QLabel("使用次数最多的提示词");
    sub->setObjectName("MutedLabel");
    titleRow->addWidget(icon);
    titleRow->addWidget(title);
    titleRow->addWidget(sub);
    titleRow->addStretch();
    contentLayout()->addLayout(titleRow);

    auto* grid = new QHBoxLayout;
    grid->setSpacing(16);

    // 从数据库取所有提示词，按 usageCount 降序取前 3
    QList<Prompt> all = DatabaseManager::instance().allPrompts();
    std::sort(all.begin(), all.end(), [](const Prompt& a, const Prompt& b) {
        return a.usageCount > b.usageCount;
    });

    int featuredCount = qMin(3, all.size());
    if (featuredCount == 0) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无精选提示词"));
        emptyLbl->setObjectName("MutedLabel");
        emptyLbl->setAlignment(Qt::AlignCenter);
        grid->addWidget(emptyLbl);
        grid->addStretch();
    } else {
        for (int i = 0; i < featuredCount; ++i) {
            const Prompt& p = all[i];
            auto* card = buildFeaturedCard(
                gradientA(p.type), gradientB(p.type), typeIcon(p.type),
                p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title,
                roleLabel(p),
                p.description.isEmpty() ? QStringLiteral("暂无描述") : p.description,
                fmtUsage(p.usageCount), fmtScore(p.securityScore),
                p.favorited ? "1" : "0");
            card->setProperty("promptId", p.id);
            grid->addWidget(card);
        }
        grid->addStretch();
    }

    contentLayout()->addLayout(grid);
}

QFrame* PromptLibraryPage::buildFeaturedCard(const QString& gradientA, const QString& gradientB,
                                             const QString& typeIcon, const QString& title,
                                             const QString& author, const QString& desc,
                                             const QString& usage, const QString& rating,
                                             const QString& favCount)
{
    auto* card = new QFrame;
    card->setObjectName("Card");
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(0, 0, 0, 16);
    layout->setSpacing(12);

    // 封面色块 (渐变) + 类型图标 + 精选标签
    auto* cover = new QFrame;
    cover->setMinimumHeight(110);
    cover->setStyleSheet(QString(
        "QFrame { background-color: qlineargradient(x1:0, y1:0, x2:1, y2:1, "
        "stop:0 %1, stop:1 %2); border-top-left-radius: 12px; border-top-right-radius: 12px; }")
        .arg(gradientA, gradientB));
    auto* coverLayout = new QHBoxLayout(cover);
    coverLayout->setContentsMargins(16, 16, 16, 16);

    auto* typeIconLbl = new QLabel;
    typeIconLbl->setPixmap(IconLoader::load(typeIcon, 28, "#ffffff").pixmap(28, 28));
    coverLayout->addWidget(typeIconLbl);
    coverLayout->addStretch();

    auto* featuredTag = new QLabel("精选");
    featuredTag->setStyleSheet(
        "background-color: rgba(245,158,11,0.9); color: #1e1b4b; "
        "border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: 600;");
    featuredTag->setAlignment(Qt::AlignCenter);
    coverLayout->addWidget(featuredTag);
    layout->addWidget(cover);

    // 标题
    auto* titleLabel = new QLabel(title);
    titleLabel->setStyleSheet("font-size: 16px; font-weight: 600; color: #e4e4e7; padding: 0 16px;");
    layout->addWidget(titleLabel);

    // 作者
    auto* authorRow = new QHBoxLayout;
    authorRow->setContentsMargins(16, 0, 16, 0);
    authorRow->setSpacing(6);
    auto* avatar = new QLabel;
    avatar->setFixedSize(22, 22);
    avatar->setStyleSheet(QString(
        "background-color: %1; border-radius: 11px; color:#fff; "
        "font-size:11px; font-weight:600;").arg(gradientA));
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setText(author.left(1));
    auto* authorLbl = new QLabel(author);
    authorLbl->setObjectName("MutedLabel");
    authorRow->addWidget(avatar);
    authorRow->addWidget(authorLbl);
    authorRow->addStretch();
    layout->addLayout(authorRow);

    // 描述 (2 行)
    auto* descLbl = new QLabel(desc);
    descLbl->setObjectName("MutedLabel");
    descLbl->setWordWrap(true);
    descLbl->setMaximumHeight(40);
    descLbl->setContentsMargins(16, 0, 16, 0);
    descLbl->setStyleSheet("padding: 0 16px;");
    layout->addWidget(descLbl);

    // 统计行
    auto* statsRow = new QHBoxLayout;
    statsRow->setContentsMargins(16, 0, 16, 0);
    statsRow->setSpacing(16);

    auto makeStat = [](const QString& icon, const QString& value, const QString& color) {
        auto* w = new QWidget;
        auto* l = new QHBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        auto* ic = new QLabel;
        ic->setPixmap(IconLoader::load(icon, 13, color).pixmap(13, 13));
        auto* v = new QLabel(value);
        v->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: 600;").arg(color));
        l->addWidget(ic);
        l->addWidget(v);
        return w;
    };
    statsRow->addWidget(makeStat("bar-chart-3", usage + " 使用", Brand::MutedForeground));
    statsRow->addWidget(makeStat("shield-check", rating, "#22c55e"));
    statsRow->addWidget(makeStat("bookmark", favCount, Brand::PrimaryLight));
    statsRow->addStretch();
    layout->addLayout(statsRow);

    // 一键使用按钮
    auto* useBtn = createPrimaryButton("一键使用", "play");
    useBtn->setStyleSheet(QString(
        "QPushButton#PrimaryButton { margin: 0 16px; }"));
    auto* btnRow = new QHBoxLayout;
    btnRow->setContentsMargins(16, 0, 16, 0);
    btnRow->addWidget(useBtn);
    layout->addLayout(btnRow);

    connect(useBtn, &QPushButton::clicked, this, [this, card]() {
        QString id = card->property("promptId").toString();
        if (!id.isEmpty()) {
            AppContext::instance().setCurrentPromptId(id);
            NavigationManager::instance().navigateTo("page-prompt-detail");
        }
    });
    return card;
}

// ============================================================
//  社区提示词列表 + 右侧栏
// ============================================================
void PromptLibraryPage::buildCommunityAndSidebar()
{
    auto* row = new QHBoxLayout;
    row->setSpacing(16);

    // 左侧: 社区列表
    auto* leftCol = new QVBoxLayout;
    leftCol->setSpacing(12);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* icon = new QLabel;
    icon->setPixmap(IconLoader::load("globe", 16, Brand::Primary).pixmap(16, 16));
    auto* title = new QLabel("提示词列表");
    title->setObjectName("SectionHeader");
    auto* sub = new QLabel("全部提示词");
    sub->setObjectName("MutedLabel");
    titleRow->addWidget(icon);
    titleRow->addWidget(title);
    titleRow->addWidget(sub);
    titleRow->addStretch();
    leftCol->addLayout(titleRow);

    // 社区卡片容器 — 可重建
    m_communityContainer = new QWidget;
    auto* containerLayout = new QVBoxLayout(m_communityContainer);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);
    leftCol->addWidget(m_communityContainer, 1);

    rebuildCommunityGrid();

    leftCol->addStretch();
    row->addLayout(leftCol, 1);
    buildRightSidebar(row);

    contentLayout()->addLayout(row);
}

// ============================================================
//  重建社区卡片网格 (按类型 + 搜索关键词筛选)
// ============================================================
void PromptLibraryPage::rebuildCommunityGrid()
{
    if (!m_communityContainer) return;

    // 清空旧内容
    QVBoxLayout* containerLayout = qobject_cast<QVBoxLayout*>(m_communityContainer->layout());
    if (!containerLayout) return;
    QLayoutItem* item;
    while ((item = containerLayout->takeAt(0)) != nullptr) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    // 从数据库获取所有提示词
    QList<Prompt> prompts;
    if (m_searchKeyword.isEmpty()) {
        prompts = DatabaseManager::instance().allPrompts();
    } else {
        prompts = DatabaseManager::instance().searchPrompts(m_searchKeyword);
    }

    // 按类型筛选
    if (m_selectedCategory > 0 && m_selectedCategory <= 5) {
        PromptType filterType = static_cast<PromptType>(m_selectedCategory - 1);
        QList<Prompt> filtered;
        for (const auto& p : prompts) {
            if (p.type == filterType) filtered.append(p);
        }
        prompts = filtered;
    }

    if (prompts.isEmpty()) {
        auto* emptyFrame = new QFrame;
        emptyFrame->setObjectName("Card");
        emptyFrame->setStyleSheet(QString(
            "QFrame#Card { background-color: %1; border: 1px dashed %2; border-radius: 10px; }")
            .arg(Brand::Card, Brand::Border));
        auto* emptyLayout = new QVBoxLayout(emptyFrame);
        emptyLayout->setAlignment(Qt::AlignCenter);
        emptyLayout->setSpacing(8);
        auto* emptyIcon = new QLabel;
        emptyIcon->setPixmap(IconLoader::load("search", 32, Brand::MutedForeground).pixmap(32, 32));
        emptyIcon->setAlignment(Qt::AlignCenter);
        auto* emptyText = new QLabel(QStringLiteral("暂无数据"));
        emptyText->setObjectName("SectionHeader");
        emptyText->setAlignment(Qt::AlignCenter);
        auto* emptyHint = new QLabel(QStringLiteral("尝试更换筛选条件或搜索关键词"));
        emptyHint->setObjectName("MutedLabel");
        emptyHint->setAlignment(Qt::AlignCenter);
        emptyLayout->addWidget(emptyIcon);
        emptyLayout->addWidget(emptyText);
        emptyLayout->addWidget(emptyHint);
        emptyFrame->setMinimumHeight(200);
        containerLayout->addWidget(emptyFrame);
        return;
    }

    // 2 列网格
    auto* grid = new QGridLayout;
    grid->setSpacing(12);

    int maxCards = qMin(prompts.size(), 12);
    for (int i = 0; i < maxCards; ++i) {
        const Prompt& p = prompts[i];
        auto* card = buildCommunityCard(
            typeColor(p.type), typeIcon(p.type),
            p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title,
            roleLabel(p),
            p.description.isEmpty() ? QStringLiteral("暂无描述") : p.description,
            p.tags,
            fmtScore(p.securityScore),
            fmtUsage(p.usageCount));
        card->setProperty("promptId", p.id);
        grid->addWidget(card, i / 2, i % 2);
    }

    containerLayout->addLayout(grid);
}

QFrame* PromptLibraryPage::buildCommunityCard(const QString& iconColor, const QString& typeIcon,
                                             const QString& title, const QString& author,
                                             const QString& desc, const QStringList& tags,
                                             const QString& rating, const QString& usage)
{
    auto* card = new QFrame;
    card->setObjectName("Card");
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 10px; }"
        "QFrame#Card:hover { border: 1px solid %3; }")
        .arg(Brand::Card, Brand::Border, Brand::Primary));
    card->setCursor(Qt::PointingHandCursor);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(8);

    // 头部: 类型图标色块 + 标题 + 作者
    auto* headRow = new QHBoxLayout;
    headRow->setSpacing(10);

    auto* iconBox = new QLabel;
    iconBox->setFixedSize(34, 34);
    iconBox->setStyleSheet(QString(
        "background-color: %1; border-radius: 8px;").arg(iconColor));
    iconBox->setAlignment(Qt::AlignCenter);
    iconBox->setPixmap(IconLoader::load(typeIcon, 16, "#ffffff").pixmap(16, 16));

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(2);
    auto* titleLabel = new QLabel(title);
    titleLabel->setStyleSheet("font-size: 14px; font-weight: 600; color: #e4e4e7;");
    auto* authorLbl = new QLabel("by " + author);
    authorLbl->setObjectName("MutedLabel");
    titleBox->addWidget(titleLabel);
    titleBox->addWidget(authorLbl);

    headRow->addWidget(iconBox);
    headRow->addLayout(titleBox);
    headRow->addStretch();
    layout->addLayout(headRow);

    // 描述 (1 行)
    auto* descLbl = new QLabel(desc);
    descLbl->setObjectName("MutedLabel");
    descLbl->setWordWrap(true);
    descLbl->setMaximumHeight(20);
    layout->addWidget(descLbl);

    // 标签 pills
    auto* tagsRow = new QHBoxLayout;
    tagsRow->setSpacing(6);
    if (tags.isEmpty()) {
        tagsRow->addWidget(createTag(QStringLiteral("无"), "default"));
    } else {
        int tagMax = qMin(3, tags.size());
        for (int i = 0; i < tagMax; ++i) {
            tagsRow->addWidget(createTag(tags[i], "info"));
        }
    }
    tagsRow->addStretch();
    layout->addLayout(tagsRow);

    // 底部: 安全评分 + 使用次数 + 查看按钮
    auto* footRow = new QHBoxLayout;
    footRow->setSpacing(12);

    auto* starIcon = new QLabel;
    starIcon->setPixmap(IconLoader::load("shield-check", 13, "#22c55e").pixmap(13, 13));
    auto* ratingLbl = new QLabel(rating);
    ratingLbl->setStyleSheet("color: #22c55e; font-size: 12px; font-weight: 600;");
    auto* usageLbl = new QLabel(usage + " 次使用");
    usageLbl->setObjectName("MutedLabel");
    footRow->addWidget(starIcon);
    footRow->addWidget(ratingLbl);
    footRow->addSpacing(8);
    footRow->addWidget(usageLbl);
    footRow->addStretch();

    auto* viewBtn = new QPushButton("查看");
    viewBtn->setObjectName("SecondaryButton");
    viewBtn->setCursor(Qt::PointingHandCursor);
    viewBtn->setStyleSheet(QString(
        "QPushButton { background-color: transparent; border: 1px solid %1; "
        "border-radius: 8px; padding: 3px 12px; color: %2; font-size: 12px; }"
        "QPushButton:hover { background-color: %3; }")
        .arg(Brand::Border, Brand::Foreground, Brand::Muted));
    footRow->addWidget(viewBtn);

    layout->addLayout(footRow);

    // 点击查看按钮 → 导航到详情
    connect(viewBtn, &QPushButton::clicked, this, [this, card]() {
        QString id = card->property("promptId").toString();
        if (!id.isEmpty()) {
            AppContext::instance().setCurrentPromptId(id);
            NavigationManager::instance().navigateTo("page-prompt-detail");
        }
    });

    return card;
}

// ============================================================
//  右侧栏 (固定宽 260px) — 热门排行 / 角色 / 最新发布
// ============================================================
void PromptLibraryPage::buildRightSidebar(QHBoxLayout* root)
{
    auto* side = new QFrame;
    side->setFixedWidth(260);
    side->setObjectName("Card");
    side->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(16, 16, 16, 16);
    sideLayout->setSpacing(16);

    // ---- 本周热门排行 Top5 (按 usageCount) ----
    auto* hotTitle = new QLabel("热门排行 Top 5");
    hotTitle->setObjectName("SectionHeader");
    sideLayout->addWidget(hotTitle);

    QList<Prompt> allPrompts = DatabaseManager::instance().allPrompts();
    std::sort(allPrompts.begin(), allPrompts.end(), [](const Prompt& a, const Prompt& b) {
        return a.usageCount > b.usageCount;
    });

    const QStringList rankColors = {"#f59e0b", "#a5b4fc", "#a5b4fc", "#71717a", "#71717a"};
    int rankCount = qMin(5, allPrompts.size());
    if (rankCount == 0) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无数据"));
        emptyLbl->setObjectName("MutedLabel");
        sideLayout->addWidget(emptyLbl);
    } else {
        for (int i = 0; i < rankCount; ++i) {
            const Prompt& p = allPrompts[i];
            auto* itemRow = new QHBoxLayout;
            itemRow->setSpacing(8);

            auto* rankLbl = new QLabel(QString::number(i + 1));
            rankLbl->setFixedSize(20, 20);
            rankLbl->setAlignment(Qt::AlignCenter);
            rankLbl->setStyleSheet(QString(
                "background-color: %1; color: #1e1b4b; border-radius: 10px; "
                "font-size: 11px; font-weight: 700;").arg(rankColors[i]));

            auto* nameBox = new QVBoxLayout;
            nameBox->setSpacing(2);
            auto* nameLbl = new QLabel(p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title);
            nameLbl->setStyleSheet("color: #e4e4e7; font-size: 12px;");
            auto* cntLbl = new QLabel(QString::number(p.usageCount) + " 次使用");
            cntLbl->setObjectName("MutedLabel");
            nameBox->addWidget(nameLbl);
            nameBox->addWidget(cntLbl);

            itemRow->addWidget(rankLbl);
            itemRow->addLayout(nameBox);
            itemRow->addStretch();
            sideLayout->addLayout(itemRow);
        }
    }

    // 分隔线
    auto* sep1 = new QFrame;
    sep1->setFrameShape(QFrame::HLine);
    sep1->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    sideLayout->addWidget(sep1);

    // ---- 热门角色 ----
    auto* creatorTitle = new QLabel("热门角色");
    creatorTitle->setObjectName("SectionHeader");
    sideLayout->addWidget(creatorTitle);

    QList<Role> roles = DatabaseManager::instance().allRoles();
    std::sort(roles.begin(), roles.end(), [](const Role& a, const Role& b) {
        return a.usageCount > b.usageCount;
    });

    const QStringList roleColors = {"#6366f1", "#0ea5e9", "#f59e0b"};
    int roleCount = qMin(3, roles.size());
    if (roleCount == 0) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无角色"));
        emptyLbl->setObjectName("MutedLabel");
        sideLayout->addWidget(emptyLbl);
    } else {
        for (int i = 0; i < roleCount; ++i) {
            const Role& r = roles[i];
            auto* cRow = new QHBoxLayout;
            cRow->setSpacing(10);

            auto* avatar = new QLabel;
            avatar->setFixedSize(32, 32);
            avatar->setStyleSheet(QString(
                "background-color: %1; border-radius: 16px; color:#fff; "
                "font-size:13px; font-weight:600;").arg(roleColors[i % 3]));
            avatar->setAlignment(Qt::AlignCenter);
            avatar->setText(r.name.left(1));

            auto* infoBox = new QVBoxLayout;
            infoBox->setSpacing(2);
            auto* nameLbl = new QLabel(r.name);
            nameLbl->setStyleSheet("color: #e4e4e7; font-size: 13px; font-weight: 600;");
            auto* roleLbl = new QLabel(QString::number(r.usageCount) + " 次使用");
            roleLbl->setObjectName("MutedLabel");
            infoBox->addWidget(nameLbl);
            infoBox->addWidget(roleLbl);

            cRow->addWidget(avatar);
            cRow->addLayout(infoBox);
            cRow->addStretch();

            auto* followBtn = new QPushButton("查看");
            followBtn->setObjectName("SecondaryButton");
            followBtn->setCursor(Qt::PointingHandCursor);
            followBtn->setStyleSheet(QString(
                "QPushButton { background-color: transparent; border: 1px solid %1; "
                "border-radius: 10px; padding: 3px 10px; color: %2; font-size: 11px; }"
                "QPushButton:hover { background-color: %3; }")
                .arg(Brand::Border, Brand::Foreground, Brand::Muted));
            followBtn->setProperty("roleId", r.id);
            cRow->addWidget(followBtn);

            connect(followBtn, &QPushButton::clicked, this, [rid = r.id]() {
                AppContext::instance().setCurrentPromptId(rid);
                NavigationManager::instance().navigateTo("page-role-detail");
            });

            sideLayout->addLayout(cRow);
        }
    }

    // 分隔线
    auto* sep2 = new QFrame;
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    sideLayout->addWidget(sep2);

    // ---- 最新发布 (按 createdAt 降序) ----
    auto* latestTitle = new QLabel("最新发布");
    latestTitle->setObjectName("SectionHeader");
    sideLayout->addWidget(latestTitle);

    QList<Prompt> latestPrompts = allPrompts;
    std::sort(latestPrompts.begin(), latestPrompts.end(), [](const Prompt& a, const Prompt& b) {
        return a.createdAt > b.createdAt;
    });

    int latestCount = qMin(3, latestPrompts.size());
    if (latestCount == 0) {
        auto* emptyLbl = new QLabel(QStringLiteral("暂无数据"));
        emptyLbl->setObjectName("MutedLabel");
        sideLayout->addWidget(emptyLbl);
    } else {
        for (int i = 0; i < latestCount; ++i) {
            const Prompt& p = latestPrompts[i];
            auto* lRow = new QHBoxLayout;
            lRow->setSpacing(8);
            auto* dot = new QLabel;
            dot->setFixedSize(6, 6);
            dot->setStyleSheet(QString("background-color: %1; border-radius: 3px;").arg(Brand::Primary));

            auto* lBox = new QVBoxLayout;
            lBox->setSpacing(2);
            auto* nameLbl = new QLabel(p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title);
            nameLbl->setStyleSheet("color: #e4e4e7; font-size: 12px;");
            QString timeStr = p.createdAt.isValid()
                ? p.createdAt.toString("MM-dd HH:mm")
                : QStringLiteral("—");
            auto* metaLbl = new QLabel("by " + roleLabel(p) + " · " + timeStr);
            metaLbl->setObjectName("MutedLabel");
            lBox->addWidget(nameLbl);
            lBox->addWidget(metaLbl);

            lRow->addWidget(dot);
            lRow->addLayout(lBox);
            lRow->addStretch();
            sideLayout->addLayout(lRow);
        }
    }

    sideLayout->addStretch();
    root->addWidget(side);
}

// ============================================================
//  槽函数
// ============================================================
void PromptLibraryPage::onPublish()
{
    NavigationManager::instance().navigateTo("page-workspace");
}

void PromptLibraryPage::onCategoryClicked()
{
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    int idx = btn->property("catIndex").toInt();
    if (idx == m_selectedCategory) return;

    // 重置所有按钮样式
    for (int i = 0; i < m_categoryButtons.size(); ++i) {
        auto* b = m_categoryButtons[i];
        if (i == idx) {
            b->setObjectName("PrimaryButton");
            b->setStyleSheet(QString());
        } else {
            b->setObjectName("SecondaryButton");
            b->setStyleSheet(QString(
                "QPushButton { background-color: transparent; border: 1px solid %1; "
                "border-radius: 8px; padding: 6px 14px; color: %2; font-size: 13px; }"
                "QPushButton:hover { background-color: %3; }")
                .arg(Brand::Border, Brand::Foreground, Brand::Muted));
        }
        b->style()->unpolish(b);
        b->style()->polish(b);
    }
    m_selectedCategory = idx;
    rebuildCommunityGrid();
}

void PromptLibraryPage::onUseFeatured()
{
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    QString id = btn->property("promptId").toString();
    if (!id.isEmpty()) {
        AppContext::instance().setCurrentPromptId(id);
        NavigationManager::instance().navigateTo("page-prompt-detail");
    }
}

void PromptLibraryPage::onSearchSubmit()
{
    m_searchKeyword = m_searchEdit->text().trimmed();
    m_selectedCategory = 0;

    // 重置分类按钮样式
    for (int i = 0; i < m_categoryButtons.size(); ++i) {
        auto* b = m_categoryButtons[i];
        if (i == 0) {
            b->setObjectName("PrimaryButton");
            b->setStyleSheet(QString());
        } else {
            b->setObjectName("SecondaryButton");
            b->setStyleSheet(QString(
                "QPushButton { background-color: transparent; border: 1px solid %1; "
                "border-radius: 8px; padding: 6px 14px; color: %2; font-size: 13px; }"
                "QPushButton:hover { background-color: %3; }")
                .arg(Brand::Border, Brand::Foreground, Brand::Muted));
        }
        b->style()->unpolish(b);
        b->style()->polish(b);
    }

    rebuildCommunityGrid();
}
