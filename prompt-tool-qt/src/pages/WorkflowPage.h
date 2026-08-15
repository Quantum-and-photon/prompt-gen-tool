#pragma once

// WorkflowPage.h — 工作流编排
// 顶部名称/操作 + 三栏(节点面板/画布/属性面板) + 底部执行日志

#include "BasePage.h"

#include <QLineEdit>
#include <QLabel>
#include <QList>
#include <QRect>
#include <QString>
#include <QWidget>

class QPushButton;
class QTextEdit;
class QSlider;
class QComboBox;
class QSpinBox;
class QFrame;

// 工作流画布 — QPainter 绘制网格点阵 + 节点间贝塞尔连接线(带箭头)
// 节点本身为子控件(绝对定位)
class WorkflowCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit WorkflowCanvas(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct NodeInfo {
        QFrame* widget = nullptr;
        QRect rect;
        QString borderColor;
        bool selected = false;
    };
    struct Edge { int from; int to; };

    QList<NodeInfo> m_nodes;
    QList<Edge> m_edges;

    QFrame* buildNode(const QString& icon, const QString& name,
                      const QString& type, const QString& borderColor,
                      bool selected, const QRect& rect);
};

class WorkflowPage : public BasePage
{
    Q_OBJECT
public:
    explicit WorkflowPage(QWidget* parent = nullptr);

private slots:
    void onRunTest();
    void onSave();
    void onPublish();
    void onToggleLog();

private:
    void buildUI();
    void buildTopBar();
    void buildMainArea();
    void buildNodePanel(QHBoxLayout* root);
    void buildPropertyPanel(QHBoxLayout* root);
    void buildLogBar();
    void addLogEntry(const QString& level, const QString& msg, const QString& color);

    QLineEdit* m_nameEdit = nullptr;
    QWidget* m_logContent = nullptr;
    bool m_logExpanded = true;

    // 工作流配置控件
    QComboBox* m_roleCombo = nullptr;
    QComboBox* m_templateCombo = nullptr;
    QComboBox* m_modelCombo = nullptr;
    QTextEdit* m_promptEdit = nullptr;
    QSlider* m_tempSlider = nullptr;
    QSpinBox* m_tokenSpin = nullptr;
    QLabel* m_tempValue = nullptr;
    QTextEdit* m_outputEdit = nullptr;
    QLabel* m_logCount = nullptr;
};
