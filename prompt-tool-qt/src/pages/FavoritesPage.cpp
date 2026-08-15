// FavoritesPage.cpp — 收藏夹页面实现

#include "FavoritesPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QButtonGroup>
#include <QEnterEvent>
#include <QFileDialog>
#include <QMessageBox>
#include <functional>
#include <QMap>

// ============================================================
//  Helper functions
// ============================================================

namespace {
    QString typeToString(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return "写作助手";
        case PromptType::Image:    return "图片生成";
        case PromptType::Video:    return "视频生成";
        case PromptType::Audio:    return "音频生成";
        case PromptType::Software: return "代码生成";
        }
        return "其他";
    }

    QString typeToTag(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return "info";
        case PromptType::Image:    return "warning";
        case PromptType::Software: return "success";
        default:                   return "default";
        }
    }

    QString typeToIcon(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return "sparkles";
        case PromptType::Image:    return "image";
        case PromptType::Video:    return "video";
        case PromptType::Audio:    return "music";
        case PromptType::Software: return "code";
        }
        return "layers";
    }
}

// ============================================================
//  FavoriteCard — 单张收藏提示词卡片（hover 显示操作按钮）
//  非 Q_OBJECT：仅重写 enterEvent/leaveEvent，无需 moc
// ============================================================
namespace {

class FavoriteCard : public QFrame
{
public:
    struct Data {
        QString promptId;    // 提示词 ID
        QString type;       // 类型文本（如 "写作助手"）
        QString typeTag;    // 类型 pill 配色：info/success/warning/default
        QString icon;       // 类型图标名
        QString title;      // 标题（单行）
        QString summary;    // 内容摘要（两行）
        QString date;       // 收藏日期
        QString usage;      // 使用次数
        QString model;      // 模型标签
        bool starred;       // 是否星标
    };

    using UnfavoriteCallback = std::function<void(const QString&)>;

    explicit FavoriteCard(const Data& d, BasePage* page, UnfavoriteCallback unfavCb)
        : m_promptId(d.promptId), m_unfavCb(std::move(unfavCb))
    {
        setObjectName("Card");
        setStyleSheet(QStringLiteral(
            "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }"
            "QFrame#Card:hover { border-color: #3f3f46; }")
            .arg(Brand::Card, Brand::Border));
        setMinimumHeight(232);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 18, 18, 18);
        layout->setSpacing(10);

        // 顶部行：类型图标 + 类型 pill ... 星标
        auto* topRow = new QHBoxLayout;
        topRow->setSpacing(8);
        auto* typeIcon = new QLabel;
        typeIcon->setPixmap(IconLoader::load(d.icon, 16, Brand::Primary).pixmap(16, 16));
        topRow->addWidget(typeIcon);
        topRow->addWidget(page->createTag(d.type, d.typeTag));
        topRow->addStretch();

        // Star button (clickable to unfavorite)
        auto* starBtn = new QPushButton;
        starBtn->setObjectName("IconButton");
        starBtn->setIcon(IconLoader::load("star", 16,
            d.starred ? QStringLiteral("#f59e0b") : Brand::MutedForeground));
        starBtn->setFixedSize(28, 28);
        starBtn->setCursor(Qt::PointingHandCursor);
        starBtn->setToolTip("取消收藏");
        connect(starBtn, &QPushButton::clicked, this, [this]() {
            if (m_unfavCb) m_unfavCb(m_promptId);
        });
        topRow->addWidget(starBtn);
        layout->addLayout(topRow);

        // 标题（粗体，单行）
        auto* titleLbl = new QLabel(d.title);
        titleLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 15px; font-weight: 700; }").arg(Brand::Foreground));
        titleLbl->setWordWrap(false);
        layout->addWidget(titleLbl);

        // 内容摘要（两行）
        auto* summaryLbl = new QLabel(d.summary);
        summaryLbl->setWordWrap(true);
        summaryLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 13px; }").arg(Brand::MutedForeground));
        summaryLbl->setFixedHeight(38);   // 约两行高度，超出截断
        layout->addWidget(summaryLbl);

        layout->addStretch();

        // 底部信息：收藏日期 · 使用次数 ... 模型标签
        auto* bottomRow = new QHBoxLayout;
        bottomRow->setSpacing(8);
        auto* dateLbl = new QLabel(d.date);
        dateLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
        bottomRow->addWidget(dateLbl);

        auto* dot1 = new QLabel(QStringLiteral("·"));
        dot1->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
        bottomRow->addWidget(dot1);

        auto* usageLbl = new QLabel(d.usage);
        usageLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
        bottomRow->addWidget(usageLbl);
        bottomRow->addStretch();
        bottomRow->addWidget(page->createTag(d.model));
        layout->addLayout(bottomRow);

        // hover 操作按钮行（默认隐藏）
        m_actions = new QWidget;
        auto* actionsLayout = new QHBoxLayout(m_actions);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsLayout->setSpacing(6);
        actionsLayout->addStretch();
        actionsLayout->addWidget(makeIconBtn("copy"));
        actionsLayout->addWidget(makeIconBtn("pencil"));
        actionsLayout->addWidget(makeIconBtn("play"));
        actionsLayout->addWidget(makeIconBtn("trash-2"));
        m_actions->setVisible(false);
        layout->addWidget(m_actions);
    }

protected:
    void enterEvent(QEnterEvent* e) override
    {
        if (m_actions) m_actions->setVisible(true);
        QFrame::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        if (m_actions) m_actions->setVisible(false);
        QFrame::leaveEvent(e);
    }

private:
    QPushButton* makeIconBtn(const QString& icon)
    {
        auto* btn = new QPushButton;
        btn->setObjectName("CardIconButton");
        btn->setIcon(IconLoader::load(icon, 14, Brand::MutedForeground));
        btn->setFixedSize(30, 30);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton#CardIconButton { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
            "QPushButton#CardIconButton:hover { background-color: %2; border-color: #3f3f46; }")
            .arg(Brand::Popover, Brand::Border));
        return btn;
    }

    QString m_promptId;
    UnfavoriteCallback m_unfavCb;
    QWidget* m_actions = nullptr;
};

} // namespace

// ============================================================
//  FavoritesPage
// ============================================================
FavoritesPage::FavoritesPage(QWidget* parent)
    : BasePage("收藏夹", parent)
{
    buildUI();
    refreshData();

    connect(&AppContext::instance(), &AppContext::promptsChanged, this, [this]() { refreshData(); });
}

void FavoritesPage::buildUI()
{
    buildHeader(contentLayout());
    buildGroupTabs(contentLayout());
    buildCardGrid(contentLayout());
    contentLayout()->addStretch();
}

void FavoritesPage::buildHeader(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(4);
    auto* titleLbl = new QLabel("收藏夹");
    titleLbl->setObjectName("H1Label");
    titleBox->addWidget(titleLbl);
    auto* descLbl = new QLabel("管理常用提示词收藏，按类型分组快速复用");
    descLbl->setObjectName("MutedLabel");
    titleBox->addWidget(descLbl);
    bar->addLayout(titleBox);

    bar->addSpacing(16);

    // Stat pills (will be updated in refreshData)
    auto* pill1 = createStatPill("star", "—", "收藏总数");
    m_statTotal = nullptr;
    // Find the value label inside pill1
    auto pillLabels = pill1->findChildren<QLabel*>();
    if (pillLabels.size() >= 2)
        m_statTotal = pillLabels[1];
    bar->addWidget(pill1);

    auto* pill2 = createStatPill("trending-up", "—", "本周新增");
    bar->addWidget(pill2);

    auto* pill3 = createStatPill("check", "—", "已使用");
    auto pill3Labels = pill3->findChildren<QLabel*>();
    if (pill3Labels.size() >= 2)
        m_statUsed = pill3Labels[1];
    bar->addWidget(pill3);

    bar->addStretch();

    auto* exportBtn = createSecondaryButton("导出", "download");
    auto* createBtn = createPrimaryButton("新建收藏夹", "plus");
    bar->addWidget(exportBtn);
    bar->addWidget(createBtn);

    parent->addLayout(bar);

    connect(createBtn, &QPushButton::clicked, this, &FavoritesPage::onCreateFolder);
    connect(exportBtn, &QPushButton::clicked, this, &FavoritesPage::onExport);
}

QWidget* FavoritesPage::createStatPill(const QString& icon, const QString& value, const QString& label)
{
    auto* frame = new QFrame;
    frame->setObjectName("StatPill");
    frame->setStyleSheet(QStringLiteral(
        "QFrame#StatPill { background-color: %1; border: 1px solid %2; border-radius: 18px; }")
        .arg(Brand::Card, Brand::Border));
    auto* layout = new QHBoxLayout(frame);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(6);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(icon, 14, Brand::Primary).pixmap(14, 14));
    layout->addWidget(iconLbl);

    auto* valueLbl = new QLabel(value);
    valueLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; font-size: 14px; font-weight: 700; }").arg(Brand::Foreground));
    layout->addWidget(valueLbl);

    auto* labelLbl = new QLabel(label);
    labelLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
    layout->addWidget(labelLbl);

    return frame;
}

void FavoritesPage::buildGroupTabs(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(8);

    auto* chipWrap = new QFrame;
    chipWrap->setObjectName("GroupTabBar");
    chipWrap->setStyleSheet(QStringLiteral(
        "QFrame#GroupTabBar { border: none; }"
        "QPushButton#GroupTab { background-color: %1; border: 1px solid %2; "
        "border-radius: 16px; padding: 6px 14px; color: %3; font-size: 13px; }"
        "QPushButton#GroupTab:hover { border-color: #3f3f46; }"
        "QPushButton#GroupTab:checked { background-color: %4; border-color: %4; "
        "color: %5; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::Primary, Brand::PrimaryFg));

    auto* chipLayout = new QHBoxLayout(chipWrap);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    m_groupTabs = new QButtonGroup(this);
    m_groupTabs->setExclusive(true);

    // "全部" tab (id=0)
    auto* allBtn = new QPushButton("全部");
    allBtn->setObjectName("GroupTab");
    allBtn->setCheckable(true);
    allBtn->setChecked(true);
    allBtn->setCursor(Qt::PointingHandCursor);
    m_groupTabs->addButton(allBtn, 0);
    chipLayout->addWidget(allBtn);

    // Type-based tabs (id=1..5)
    const QStringList typeTabs = {"写作助手", "图片生成", "视频生成", "音频生成", "代码生成"};
    for (int i = 0; i < typeTabs.size(); ++i) {
        auto* btn = new QPushButton(typeTabs[i]);
        btn->setObjectName("GroupTab");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        m_groupTabs->addButton(btn, i + 1);
        chipLayout->addWidget(btn);
    }

    bar->addWidget(chipWrap);
    bar->addStretch();
    parent->addLayout(bar);

    connect(m_groupTabs, &QButtonGroup::idClicked, this, &FavoritesPage::onGroupClicked);
}

void FavoritesPage::buildCardGrid(QVBoxLayout* parent)
{
    m_cardGrid = new QGridLayout;
    m_cardGrid->setSpacing(16);

    for (int c = 0; c < 3; ++c)
        m_cardGrid->setColumnStretch(c, 1);

    parent->addLayout(m_cardGrid, 1);
}

void FavoritesPage::refreshData()
{
    auto& db = DatabaseManager::instance();
    QList<Prompt> favorites = db.favoritedPrompts();

    // Update stat pills
    int totalFav = favorites.size();
    int usedCount = 0;
    QDate weekAgo = QDate::currentDate().addDays(-7);
    int newThisWeek = 0;
    for (const auto& p : favorites) {
        if (p.usageCount > 0) ++usedCount;
        if (p.updatedAt.isValid() && p.updatedAt.date() >= weekAgo)
            ++newThisWeek;
    }

    // Update stat values by finding value labels in stat pills
    // We stored m_statTotal and m_statUsed, let's update them
    if (m_statTotal) m_statTotal->setText(QString::number(totalFav));
    if (m_statUsed) m_statUsed->setText(QString::number(usedCount));

    // Update "全部" tab text with count
    auto* allBtn = m_groupTabs->button(0);
    if (allBtn) allBtn->setText(QString("全部 %1").arg(totalFav));

    // Clear existing grid
    QLayoutItem* child;
    while ((child = m_cardGrid->takeAt(0)) != nullptr) {
        delete child->widget();
        delete child;
    }

    // Determine filter based on selected group tab
    int selectedId = m_groupTabs->checkedId();
    QList<Prompt> filtered = favorites;
    if (selectedId > 0) {
        PromptType filterType = static_cast<PromptType>(selectedId - 1);
        filtered.clear();
        for (const auto& p : favorites) {
            if (p.type == filterType)
                filtered.append(p);
        }
    }

    // Unfavorite callback
    auto unfavCb = [this](const QString& promptId) {
        DatabaseManager::instance().setFavorited(promptId, false);
        emit AppContext::instance().promptsChanged();
        refreshData();
    };

    // Populate cards
    for (int i = 0; i < filtered.size(); ++i) {
        const auto& p = filtered[i];

        FavoriteCard::Data data;
        data.promptId = p.id;
        data.type = typeToString(p.type);
        data.typeTag = typeToTag(p.type);
        data.icon = typeToIcon(p.type);
        data.title = p.title.isEmpty() ? "未命名" : p.title;
        data.summary = p.description.isEmpty() ? "暂无描述" : p.description;
        if (data.summary.length() > 80)
            data.summary = data.summary.left(80) + "...";
        data.date = p.updatedAt.isValid() ? p.updatedAt.toString("yyyy-MM-dd") : "—";
        data.usage = QString("%1 次").arg(p.usageCount);
        data.model = p.modelId.isEmpty() ? "—" : p.modelId;
        data.starred = p.favorited;

        auto* card = new FavoriteCard(data, this, unfavCb);
        m_cardGrid->addWidget(card, i / 3, i % 3);
    }

    if (filtered.isEmpty()) {
        auto* emptyLbl = new QLabel("暂无收藏提示词");
        emptyLbl->setObjectName("MutedLabel");
        emptyLbl->setAlignment(Qt::AlignCenter);
        emptyLbl->setStyleSheet("font-size: 14px; padding: 40px;");
        m_cardGrid->addWidget(emptyLbl, 0, 0, 1, 3);
    }
}

void FavoritesPage::onCreateFolder()
{
    // Placeholder: new folder creation
    QMessageBox::information(this, "提示", "新建收藏夹功能即将上线");
}

void FavoritesPage::onExport()
{
    auto& db = DatabaseManager::instance();
    QList<Prompt> favorites = db.favoritedPrompts();
    if (favorites.isEmpty()) {
        QMessageBox::information(this, "提示", "暂无收藏提示词可导出");
        return;
    }

    QString dirPath = QFileDialog::getExistingDirectory(this, "选择导出目录");
    if (dirPath.isEmpty()) return;

    bool ok = ExportService::instance().exportBatch(favorites, dirPath, "json");
    if (ok)
        QMessageBox::information(this, "导出成功",
            QString("已导出 %1 条收藏提示词到:\n%2").arg(favorites.size()).arg(dirPath));
    else
        QMessageBox::warning(this, "导出失败", "导出收藏失败，请检查目录权限。");
}

void FavoritesPage::onGroupClicked(int id)
{
    Q_UNUSED(id);
    refreshData();
}
