#pragma once

#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QLabel>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFrame>
#include <QShowEvent>

#include "core/BrandTokens.h"
#include "core/IconLoader.h"

// 页面基类 — 提供统一的滚动区域和内容容器
class BasePage : public QWidget
{
    Q_OBJECT
public:
    void navigateTo(const QString& pageId) { emit navigationRequested(pageId); }

signals:
    void navigationRequested(const QString& pageId);

public:
    explicit BasePage(const QString& title, QWidget* parent = nullptr)
        : QWidget(parent), m_title(title)
    {
        auto* outerLayout = new QVBoxLayout(this);
        outerLayout->setContentsMargins(0, 0, 0, 0);
        outerLayout->setSpacing(0);

        // 滚动区域
        m_scroll = new QScrollArea;
        m_scroll->setWidgetResizable(true);
        m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        // 内容容器
        m_content = new QWidget;
        m_contentLayout = new QVBoxLayout(m_content);
        m_contentLayout->setContentsMargins(Brand::ContentPadding, Brand::ContentPadding,
                                            Brand::ContentPadding, Brand::ContentPadding);
        m_contentLayout->setSpacing(20);

        m_scroll->setWidget(m_content);
        outerLayout->addWidget(m_scroll);
    }

    QVBoxLayout* contentLayout() { return m_contentLayout; }
    QString title() const { return m_title; }

    // 辅助方法: 创建标题行 (标题 + 描述 + 右侧操作按钮)
    QHBoxLayout* createHeaderRow(const QString& description = QString())
    {
        auto* layout = new QHBoxLayout;
        layout->setSpacing(12);

        auto* titleBox = new QVBoxLayout;
        titleBox->setSpacing(4);

        auto* titleLabel = new QLabel(m_title);
        titleLabel->setObjectName("H1Label");
        titleBox->addWidget(titleLabel);

        if (!description.isEmpty()) {
            auto* descLabel = new QLabel(description);
            descLabel->setObjectName("MutedLabel");
            titleBox->addWidget(descLabel);
        }

        layout->addLayout(titleBox);
        layout->addStretch();

        return layout;
    }

    // 辅助方法: 创建卡片
    QFrame* createCard(QVBoxLayout*& cardLayout)
    {
        auto* card = new QFrame;
        card->setObjectName("Card");
        cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(20, 20, 20, 20);
        cardLayout->setSpacing(12);
        return card;
    }

    // 辅助方法: 创建 Primary 按钮
    QPushButton* createPrimaryButton(const QString& text, const QString& icon = QString())
    {
        auto* btn = new QPushButton(text);
        btn->setObjectName("PrimaryButton");
        btn->setCursor(Qt::PointingHandCursor);
        if (!icon.isEmpty()) {
            btn->setIcon(IconLoader::load(icon, 14, Brand::PrimaryFg));
        }
        return btn;
    }

    // 辅助方法: 创建 Secondary 按钮
    QPushButton* createSecondaryButton(const QString& text, const QString& icon = QString())
    {
        auto* btn = new QPushButton(text);
        btn->setObjectName("SecondaryButton");
        btn->setCursor(Qt::PointingHandCursor);
        if (!icon.isEmpty()) {
            btn->setIcon(IconLoader::load(icon, 14, "#71717a"));
        }
        return btn;
    }

    // 辅助方法: 创建 Tag pill
    QLabel* createTag(const QString& text, const QString& type = "default")
    {
        auto* label = new QLabel(text);
        if (type == "success") label->setObjectName("TagSuccess");
        else if (type == "warning") label->setObjectName("TagWarning");
        else if (type == "error") label->setObjectName("TagError");
        else if (type == "info") label->setObjectName("TagInfo");
        else label->setObjectName("TagPill");
        label->setAlignment(Qt::AlignCenter);
        return label;
    }

    // Override to refresh page data when shown
    virtual void refreshData() {}

    // Track if data has been loaded at least once
    bool m_dataLoaded = false;

protected:
    void showEvent(QShowEvent* event) override
    {
        QWidget::showEvent(event);
        if (!m_dataLoaded) {
            refreshData();
            m_dataLoaded = true;
        } else {
            refreshData();
        }
    }

protected:
    QString m_title;
    QScrollArea* m_scroll;
    QWidget* m_content;
    QVBoxLayout* m_contentLayout;
};
