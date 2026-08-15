// NotesPage.cpp — 笔记编辑页面实现
// 编辑当前提示词的笔记/注释内容

#include "NotesPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/PromptService.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QLineEdit>
#include <QComboBox>
#include <QTextEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QDateTime>
#include <QVariant>
#include <QMessageBox>

NotesPage::NotesPage(QWidget* parent)
    : BasePage("笔记编辑", parent)
{
    buildUI();

    // 数据变更后刷新列表
    connect(&AppContext::instance(), &AppContext::promptsChanged, this, [this]() {
        // 保存当前选中 ID
        QString currentId = property("currentPromptId").toString();

        // 重新加载列表
        QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
        m_notesList->clear();
        for (const auto& p : prompts) {
            auto* item = new QListWidgetItem(p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title);
            item->setData(Qt::UserRole, p.id);
            m_notesList->addItem(item);
            if (p.id == currentId) m_notesList->setCurrentItem(item);
        }

        // 更新计数
        if (auto* cnt = m_notesList->parent()->findChild<QLabel*>("NotesCountLabel"))
            cnt->setText(QStringLiteral("共 %1 条笔记").arg(prompts.size()));

        if (prompts.isEmpty()) {
            m_notesList->clear();
            auto* empty = new QListWidgetItem(QStringLiteral("暂无数据"));
            empty->setFlags(Qt::NoItemFlags);
            empty->setTextAlignment(Qt::AlignCenter);
            m_notesList->addItem(empty);
        }
    });

    // 初始加载当前提示词
    const QString promptId = AppContext::instance().currentPromptId();
    if (!promptId.isEmpty()) {
        // 选中列表中对应的项
        for (int i = 0; i < m_notesList->count(); ++i) {
            if (m_notesList->item(i)->data(Qt::UserRole).toString() == promptId) {
                m_notesList->setCurrentRow(i);
                break;
            }
        }
    } else {
        // 无选中提示词，显示提示
        onNoteSelected(-1);
    }
}

void NotesPage::buildUI()
{
    buildTopBar(contentLayout());

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    contentLayout()->addLayout(mainLayout, 1);

    buildLeftList(mainLayout);
    buildRightEditor(mainLayout);

    refreshWordCount();
}

void NotesPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* backBtn = createSecondaryButton("返回", "arrow-left");

    auto* titleLbl = new QLabel("笔记编辑");
    titleLbl->setObjectName("H1Label");

    bar->addWidget(backBtn);
    bar->addSpacing(4);
    bar->addWidget(titleLbl);
    bar->addStretch();

    auto* saveBtn = createPrimaryButton("保存", "save");
    auto* deleteBtn = createSecondaryButton("删除", "trash-2");

    bar->addWidget(saveBtn);
    bar->addWidget(deleteBtn);

    parent->addLayout(bar);

    connect(backBtn, &QPushButton::clicked, this, &NotesPage::onBack);
    connect(saveBtn, &QPushButton::clicked, this, &NotesPage::onSave);
    connect(deleteBtn, &QPushButton::clicked, this, &NotesPage::onDelete);
}

void NotesPage::buildLeftList(QHBoxLayout* root)
{
    auto* leftFrame = new QFrame;
    leftFrame->setObjectName("Card");
    leftFrame->setFixedWidth(240);
    auto* leftLayout = new QVBoxLayout(leftFrame);
    leftLayout->setContentsMargins(16, 16, 16, 16);
    leftLayout->setSpacing(12);

    auto* listTitle = new QLabel("笔记列表");
    listTitle->setObjectName("SectionHeader");
    leftLayout->addWidget(listTitle);

    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
    auto* countLbl = new QLabel(QStringLiteral("共 %1 条笔记").arg(prompts.size()));
    countLbl->setObjectName("NotesCountLabel");
    countLbl->setStyleSheet("color: #71717a; font-size: 12px;");
    leftLayout->addWidget(countLbl);

    m_notesList = new QListWidget;
    m_notesList->setObjectName("NotesList");
    for (const auto& p : prompts) {
        auto* item = new QListWidgetItem(p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title);
        item->setData(Qt::UserRole, p.id);
        m_notesList->addItem(item);
    }

    if (prompts.isEmpty()) {
        auto* empty = new QListWidgetItem(QStringLiteral("暂无数据"));
        empty->setFlags(Qt::NoItemFlags);
        empty->setTextAlignment(Qt::AlignCenter);
        m_notesList->addItem(empty);
    }

    // 选中当前提示词
    const QString currentId = AppContext::instance().currentPromptId();
    if (!currentId.isEmpty()) {
        for (int i = 0; i < m_notesList->count(); ++i) {
            if (m_notesList->item(i)->data(Qt::UserRole).toString() == currentId) {
                m_notesList->setCurrentRow(i);
                break;
            }
        }
    } else if (m_notesList->count() > 0 && (m_notesList->item(0)->flags() != Qt::NoItemFlags)) {
        m_notesList->setCurrentRow(0);
    }

    leftLayout->addWidget(m_notesList, 1);

    root->addWidget(leftFrame);

    connect(m_notesList, &QListWidget::currentRowChanged, this, &NotesPage::onNoteSelected);
}

void NotesPage::buildRightEditor(QHBoxLayout* root)
{
    auto* rightLayout = new QVBoxLayout;
    rightLayout->setSpacing(16);
    root->addLayout(rightLayout, 1);

    // ---- 编辑卡片 ----
    QVBoxLayout* editLayout;
    auto* editCard = createCard(editLayout);
    rightLayout->addWidget(editCard, 1);

    // 标题
    auto* titleLabel = new QLabel("标题");
    titleLabel->setObjectName("MutedLabel");
    editLayout->addWidget(titleLabel);

    m_titleEdit = new QLineEdit;
    m_titleEdit->setObjectName("NoteTitle");
    editLayout->addWidget(m_titleEdit);

    // 分类
    auto* catLabel = new QLabel("分类");
    catLabel->setObjectName("MutedLabel");
    editLayout->addWidget(catLabel);

    m_categoryCombo = new QComboBox;
    m_categoryCombo->setObjectName("CategoryCombo");
    m_categoryCombo->addItem("写作助手", "writing");
    m_categoryCombo->addItem("代码生成", "code");
    m_categoryCombo->addItem("营销文案", "marketing");
    m_categoryCombo->addItem("翻译", "translation");
    m_categoryCombo->addItem("其他", "other");
    editLayout->addWidget(m_categoryCombo);

    // 标签
    auto* tagLabel = new QLabel("标签");
    tagLabel->setObjectName("MutedLabel");
    editLayout->addWidget(tagLabel);

    auto* tagRow = new QHBoxLayout;
    tagRow->setSpacing(8);
    m_tagInput = new QLineEdit;
    m_tagInput->setPlaceholderText("输入标签后点击添加...");
    m_addTagBtn = createSecondaryButton("添加", "plus");
    m_addTagBtn->setFixedWidth(72);
    tagRow->addWidget(m_tagInput, 1);
    tagRow->addWidget(m_addTagBtn);
    editLayout->addLayout(tagRow);

    // 已添加标签 pills 容器
    m_tagsContainer = new QFrame;
    m_tagsContainer->setObjectName("TagsContainer");
    auto* tagsLayout = new QHBoxLayout(m_tagsContainer);
    tagsLayout->setContentsMargins(0, 0, 0, 0);
    tagsLayout->setSpacing(8);
    tagsLayout->addStretch();
    editLayout->addWidget(m_tagsContainer);

    // 内容
    auto* contentLabel = new QLabel("内容");
    contentLabel->setObjectName("MutedLabel");
    editLayout->addWidget(contentLabel);

    m_contentEdit = new QTextEdit;
    m_contentEdit->setObjectName("NoteContent");
    editLayout->addWidget(m_contentEdit, 1);

    // 底部信息栏
    buildInfoBar(editLayout);

    connect(m_addTagBtn, &QPushButton::clicked, this, &NotesPage::onAddTag);
    connect(m_contentEdit, &QTextEdit::textChanged, this, &NotesPage::onContentChanged);

    // 初始加载
    const QString currentId = AppContext::instance().currentPromptId();
    if (currentId.isEmpty() && m_notesList->count() > 0
        && m_notesList->currentItem() && m_notesList->currentItem()->flags() != Qt::NoItemFlags) {
        // 如果没有当前提示词但有列表项，加载第一项
        onNoteSelected(m_notesList->currentRow());
    } else if (currentId.isEmpty()) {
        // 显示提示信息
        onNoteSelected(-1);
    }
}

void NotesPage::buildInfoBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(24);

    auto* createCap = new QLabel("创建时间");
    createCap->setObjectName("MutedLabel");
    m_createTimeLbl = new QLabel("—");
    m_createTimeLbl->setObjectName("MonoLabel");

    auto* modifyCap = new QLabel("修改时间");
    modifyCap->setObjectName("MutedLabel");
    m_modifyTimeLbl = new QLabel("—");
    m_modifyTimeLbl->setObjectName("MonoLabel");

    auto* wordCap = new QLabel("字数");
    wordCap->setObjectName("MutedLabel");
    m_wordCountLbl = new QLabel("0");
    m_wordCountLbl->setObjectName("MonoLabel");

    bar->addWidget(createCap);
    bar->addWidget(m_createTimeLbl);
    bar->addSpacing(8);
    bar->addWidget(modifyCap);
    bar->addWidget(m_modifyTimeLbl);
    bar->addSpacing(8);
    bar->addWidget(wordCap);
    bar->addWidget(m_wordCountLbl);
    bar->addStretch();

    parent->addLayout(bar);
}

void NotesPage::addTagPill(const QString& text)
{
    auto* tagsLayout = qobject_cast<QHBoxLayout*>(m_tagsContainer->layout());
    if (!tagsLayout)
        return;

    auto* pill = createTag(text, "default");
    // 末尾为弹簧，将 pill 插入到弹簧之前，保持左对齐
    tagsLayout->insertWidget(tagsLayout->count() - 1, pill);
}

void NotesPage::refreshWordCount()
{
    if (!m_contentEdit || !m_wordCountLbl)
        return;
    int count = m_contentEdit->toPlainText().length();
    m_wordCountLbl->setText(QString::number(count));
}

// ============================================================
//  槽函数
// ============================================================

void NotesPage::onBack()
{
    NavigationManager::instance().navigateTo("page-workspace");
}

void NotesPage::onSave()
{
    const QString promptId = property("currentPromptId").toString();
    if (promptId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个提示词。"));
        return;
    }

    Prompt p = DatabaseManager::instance().getPrompt(promptId);
    if (p.id.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("提示词不存在。"));
        return;
    }

    p.title = m_titleEdit->text().trimmed();
    if (p.title.isEmpty()) p.title = QStringLiteral("(未命名)");
    p.content = m_contentEdit->toPlainText();
    p.tags = property("currentTags").value<QStringList>();

    // 分类映射
    const int catIdx = m_categoryCombo->currentIndex();
    if (catIdx >= 0)
        p.categoryId = m_categoryCombo->itemData(catIdx).toString();

    p.updatedAt = QDateTime::currentDateTime();

    DatabaseManager::instance().updatePrompt(p);

    QMessageBox::information(this, QStringLiteral("保存成功"),
        QStringLiteral("笔记「%1」已保存。").arg(p.title));
}

void NotesPage::onDelete()
{
    const QString promptId = property("currentPromptId").toString();
    if (promptId.isEmpty()) return;

    const auto ret = QMessageBox::question(this, QStringLiteral("删除笔记"),
        QStringLiteral("确认删除当前笔记？此操作不可撤销。"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    DatabaseManager::instance().deletePrompt(promptId);
    AppContext::instance().setCurrentPromptId(QString());

    // 清空编辑区
    m_titleEdit->clear();
    m_contentEdit->clear();
    setProperty("currentPromptId", QString());

    // 选中第一项（如果有）
    if (m_notesList->count() > 0 && m_notesList->item(0)->flags() != Qt::NoItemFlags)
        m_notesList->setCurrentRow(0);
    else
        onNoteSelected(-1);
}

void NotesPage::onAddTag()
{
    const QString promptId = property("currentPromptId").toString();
    if (promptId.isEmpty()) return;

    QString text = m_tagInput->text().trimmed();
    if (text.isEmpty())
        return;

    addTagPill(text);
    m_tagInput->clear();

    // 更新存储的标签
    QStringList tags = property("currentTags").value<QStringList>();
    tags.append(text);
    setProperty("currentTags", QVariant::fromValue(tags));
}

void NotesPage::onNoteSelected(int row)
{
    // 清除现有标签
    auto* tagsLayout = qobject_cast<QHBoxLayout*>(m_tagsContainer->layout());
    if (tagsLayout) {
        while (tagsLayout->count() > 1) {
            QLayoutItem* item = tagsLayout->takeAt(0);
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
    }

    // row == -1 表示无选中
    if (row < 0 || row >= m_notesList->count()) {
        setProperty("currentPromptId", QString());
        m_titleEdit->setText(QString());
        m_titleEdit->setReadOnly(true);
        m_contentEdit->setPlainText(QStringLiteral("请先选择一个提示词"));
        m_contentEdit->setReadOnly(true);
        m_tagInput->setEnabled(false);
        m_addTagBtn->setEnabled(false);
        m_createTimeLbl->setText("—");
        m_modifyTimeLbl->setText("—");
        refreshWordCount();
        return;
    }

    auto* item = m_notesList->item(row);
    if (!item || item->flags() == Qt::NoItemFlags) {
        onNoteSelected(-1);
        return;
    }

    const QString promptId = item->data(Qt::UserRole).toString();
    setProperty("currentPromptId", promptId);
    AppContext::instance().setCurrentPromptId(promptId);

    // 加载提示词
    const Prompt p = DatabaseManager::instance().getPrompt(promptId);
    if (p.id.isEmpty()) {
        onNoteSelected(-1);
        return;
    }

    m_titleEdit->setText(p.title);
    m_titleEdit->setReadOnly(false);
    m_contentEdit->setPlainText(p.content.isEmpty() ? p.description : p.content);
    m_contentEdit->setReadOnly(false);
    m_tagInput->setEnabled(true);
    m_addTagBtn->setEnabled(true);

    // 设置分类
    int catIdx = 0;
    for (int i = 0; i < m_categoryCombo->count(); ++i) {
        if (m_categoryCombo->itemData(i).toString() == p.categoryId) {
            catIdx = i; break;
        }
    }
    m_categoryCombo->setCurrentIndex(catIdx);

    // 设置标签
    setProperty("currentTags", QVariant::fromValue(p.tags));
    for (const auto& tag : p.tags) {
        addTagPill(tag);
    }

    // 设置时间
    m_createTimeLbl->setText(p.createdAt.isValid()
        ? p.createdAt.toString("yyyy-MM-dd HH:mm") : QStringLiteral("—"));
    m_modifyTimeLbl->setText(p.updatedAt.isValid()
        ? p.updatedAt.toString("yyyy-MM-dd HH:mm") : QStringLiteral("—"));

    refreshWordCount();
}

void NotesPage::onContentChanged()
{
    refreshWordCount();
}
