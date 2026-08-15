#pragma once

#include <QString>
#include <QColor>
#include <QFont>

// 品牌 Token 常量 — 匹配 HTML 原型 pgt 暗色主题
namespace Brand {
    // 主色 (Indigo)
    inline const QString Primary      = "#818cf8";
    inline const QString PrimaryDark  = "#6366f1";
    inline const QString PrimaryLight = "#a5b4fc";
    inline const QString PrimaryFg    = "#1e1b4b";

    // 中性色
    inline const QString Background   = "#0a0a0f";
    inline const QString Card         = "#14141c";
    inline const QString Popover      = "#1a1a26";
    inline const QString Muted        = "#1a1a26";
    inline const QString Border       = "#27272a";
    inline const QString Input        = "#27272a";

    // 文字
    inline const QString Foreground       = "#e4e4e7";
    inline const QString MutedForeground  = "#71717a";

    // 状态色
    inline const QColor Success = QColor("#22c55e");
    inline const QColor Warning = QColor("#f59e0b");
    inline const QColor Error   = QColor("#ef4444");
    inline const QColor Info    = QColor("#3b82f6");

    // 字体
    inline const QString FontSans = QStringLiteral("Inter, Microsoft YaHei UI, Segoe UI, sans-serif");
    inline const QString FontMono = QStringLiteral("JetBrains Mono, Cascadia Code, Consolas, monospace");

    // 圆角
    inline const int RadiusSmall  = 4;
    inline const int RadiusMedium = 8;
    inline const int RadiusLarge  = 12;

    // 布局
    inline const int SidebarWidth  = 240;
    inline const int TopBarHeight  = 56;
    inline const int ContentPadding = 24;
}
