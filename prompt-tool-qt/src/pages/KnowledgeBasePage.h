#pragma once

// KnowledgeBasePage.h — 知识库
// 顶部统计 + 三栏(知识库列表/文档管理/检索测试)

#include "BasePage.h"

#include <QTableWidget>
#include <QLineEdit>
#include <QSlider>
#include <QSpinBox>
#include <QLabel>
#include <QList>

class StatCard;
class QFrame;

class KnowledgeBasePage : public BasePage
{
    Q_OBJECT
public:
    explicit KnowledgeBasePage(QWidget* parent = nullptr);

private slots:
    void onUpload();
    void onRebuildIndex();
    void onSearch();
    void onKbSelected(int idx);

private:
    void buildUI();
    void buildHeader();
    void buildStatsBar();
    void buildMainArea();
    void buildKbList(QHBoxLayout* root);
    void buildDocArea(QHBoxLayout* root);
    void buildRetrievalPanel(QHBoxLayout* root);
    void populateTable();
    QWidget* createRowActions(int row);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

    // 统计
    StatCard* m_cardKb = nullptr;
    StatCard* m_cardDocs = nullptr;
    StatCard* m_cardIndexed = nullptr;
    StatCard* m_cardDim = nullptr;

    // 知识库列表
    QWidget* m_kbContainer = nullptr;
    QList<QFrame*> m_kbCards;
    int m_selectedKb = 0;

    // 文档表格
    QTableWidget* m_docTable = nullptr;

    // 检索面板
    QLineEdit* m_queryEdit = nullptr;
    QSlider* m_thresholdSlider = nullptr;
    QLabel* m_thresholdValue = nullptr;
    QSpinBox* m_topNSpin = nullptr;
    QWidget* m_resultsContainer = nullptr;
};
