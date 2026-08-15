#pragma once

#include <QObject>
#include <QString>
#include <QHash>
#include <QIcon>
#include <QPixmap>

// 图标加载器 — 使用 Qt 内置 SVG 渲染，无需外部图标文件
// 通过内联 SVG 数据生成常用 Lucide 风格图标
class IconLoader : public QObject
{
    Q_OBJECT
public:
    static IconLoader& instance();

    // 返回带颜色的 Lucide 风格 SVG 图标
    static QIcon load(const QString& name, int size = 16, const QString& color = "#71717a");
    static QIcon loadActive(const QString& name, int size = 16);

    // 导航图标
    static QIcon dashboard(int size = 18);
    static QIcon workspace(int size = 18);
    static QIcon management(int size = 18);
    static QIcon security(int size = 18);
    static QIcon settings(int size = 18);

    // 通用图标
    static QIcon search(int size = 16);
    static QIcon bell(int size = 16);
    static QIcon user(int size = 16);
    static QIcon back(int size = 16);
    static QIcon add(int size = 16);
    static QIcon trash(int size = 16);
    static QIcon edit(int size = 16);
    static QIcon copy(int size = 16);
    static QIcon download(int size = 16);
    static QIcon upload(int size = 16);
    static QIcon refresh(int size = 16);
    static QIcon play(int size = 16);
    static QIcon save(int size = 16);
    static QIcon star(int size = 16);
    static QIcon starFilled(int size = 16);
    static QIcon check(int size = 16);
    static QIcon close(int size = 16);
    static QIcon filter(int size = 16);
    static QIcon more(int size = 16);
    static QIcon sparkles(int size = 16);
    static QIcon file(int size = 16);
    static QIcon folder(int size = 16);
    static QIcon tag(int size = 16);
    static QIcon shield(int size = 16);
    static QIcon chart(int size = 16);
    static QIcon cpu(int size = 16);
    static QIcon database(int size = 16);
    static QIcon code(int size = 16);
    static QIcon book(int size = 16);
    static QIcon workflow(int size = 16);
    static QIcon layers(int size = 16);
    static QIcon clock(int size = 16);
    static QIcon exportIcon(int size = 16);
    static QIcon history(int size = 16);
    static QIcon help(int size = 16);
    static QIcon link(int size = 16);
    static QIcon list(int size = 16);
    static QIcon grid(int size = 16);
    static QIcon eye(int size = 16);
    static QIcon chevronRight(int size = 16);
    static QIcon chevronDown(int size = 16);
    static QIcon chevronLeft(int size = 16);

private:
    IconLoader() = default;
    static QString svgWrap(const QString& pathData, int size, const QString& color);
    static QIcon fromSvg(const QString& svg, int size);
};
