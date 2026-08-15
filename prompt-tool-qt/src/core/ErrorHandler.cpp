#include "core/ErrorHandler.h"
#include "core/Logger.h"
#include "core/BrandTokens.h"
#include "core/NotificationService.h"

#include <QMessageBox>
#include <QLabel>
#include <QTimer>
#include <QHBoxLayout>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QPainter>
#include <QPainterPath>
#include <QGuiApplication>
#include <QScreen>

namespace {

// ============================================================
//  ToastWidget — 右下角半透明圆角 Toast 通知
//  非阻塞：淡入显示，3 秒后自动淡出并关闭
//  样式：背景 Brand::Popover，边框 Brand::Border，圆角 8px
//  无 Q_OBJECT（使用 lambda 连接），避免在 .cpp 中引入 moc
// ============================================================
class ToastWidget : public QWidget
{
public:
    explicit ToastWidget(const QString& message, const QColor& accent, QWidget* parent = nullptr)
        : QWidget(parent)
        , m_message(message)
        , m_accent(accent)
    {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_DeleteOnClose);
        setFocusPolicy(Qt::NoFocus);

        m_label = new QLabel(message, this);
        m_label->setWordWrap(true);
        m_label->setTextFormat(Qt::PlainText);
        m_label->setStyleSheet(
            QStringLiteral("QLabel{color:%1;font-size:13px;background:transparent;}")
                .arg(Brand::Foreground));

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(18, 10, 18, 10);
        layout->setSpacing(0);
        layout->addWidget(m_label);

        // 透明度效果
        m_opacity = new QGraphicsOpacityEffect(this);
        m_opacity->setOpacity(0.0);
        setGraphicsEffect(m_opacity);

        adjustSize();
        resize(qMax(width(), 260), qMax(height(), 42));

        // 淡入动画
        m_fadeIn = new QPropertyAnimation(m_opacity, "opacity", this);
        m_fadeIn->setDuration(250);
        m_fadeIn->setStartValue(0.0);
        m_fadeIn->setEndValue(1.0);

        // 淡出动画
        m_fadeOut = new QPropertyAnimation(m_opacity, "opacity", this);
        m_fadeOut->setDuration(300);
        m_fadeOut->setStartValue(1.0);
        m_fadeOut->setEndValue(0.0);
        connect(m_fadeOut, &QPropertyAnimation::finished, this, &QWidget::close);

        // 3 秒后触发淡出
        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        m_timer->setInterval(3000);
        connect(m_timer, &QTimer::timeout, this, [this]() { m_fadeOut->start(); });
    }

    void appear()
    {
        show();
        m_fadeIn->start();
        m_timer->start();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // 半透明背景卡片
        QColor bg(Brand::Popover);
        bg.setAlpha(232);
        QColor border(Brand::Border);

        QPainterPath path;
        path.addRoundedRect(QRectF(0.5, 0.5, width() - 1, height() - 1),
                            Brand::RadiusMedium, Brand::RadiusMedium);
        p.fillPath(path, bg);

        QPen pen(border);
        pen.setWidth(1);
        p.setPen(pen);
        p.drawPath(path);

        // 左侧严重级别强调色条
        QPainterPath bar;
        bar.addRoundedRect(QRectF(0, 0, 4, height()), 2, 2);
        p.fillPath(bar, m_accent);
    }

private:
    QLabel* m_label = nullptr;
    QGraphicsOpacityEffect* m_opacity = nullptr;
    QPropertyAnimation* m_fadeIn = nullptr;
    QPropertyAnimation* m_fadeOut = nullptr;
    QTimer* m_timer = nullptr;
    QString m_message;
    QColor m_accent;
};

} // namespace

// ============================================================
//  ErrorHandler 实现
// ============================================================

ErrorHandler& ErrorHandler::instance()
{
    static ErrorHandler inst;
    return inst;
}

ErrorHandler::ErrorHandler() = default;

void ErrorHandler::setToastParent(QWidget* parent)
{
    m_toastParent = parent;
}

QString ErrorHandler::titleFor(ErrorSeverity severity) const
{
    switch (severity) {
    case Info:     return QStringLiteral("提示");
    case Warning:  return QStringLiteral("警告");
    case Error:    return QStringLiteral("错误");
    case Critical: return QStringLiteral("严重错误");
    }
    return QStringLiteral("通知");
}

void ErrorHandler::report(const QString& message, ErrorSeverity severity, const QString& context)
{
    // 1. 写入日志（severity 映射到 Logger::Level）
    auto& log = Logger::instance();
    const QString category = context.isEmpty()
                                 ? QStringLiteral("ErrorHandler")
                                 : context;
    switch (severity) {
    case Info:     log.info(category, message);     break;
    case Warning:  log.warning(category, message);  break;
    case Error:    log.error(category, message);    break;
    case Critical: log.critical(category, message); break;
    }

    // 2. 发出错误上报信号
    emit errorReported(message, static_cast<int>(severity));

    // 3. 触发对应级别的 UI 反馈
    switch (severity) {
    case Info:
    case Warning:
        showToast(message, severity);
        emit notificationShown(titleFor(severity), message);
        break;
    case Error:
        QMessageBox::warning(m_toastParent, titleFor(severity), message);
        emit notificationShown(titleFor(severity), message);
        break;
    case Critical:
        QMessageBox::critical(m_toastParent, titleFor(severity), message);
        NotificationService::instance().notifyError(titleFor(severity), message);
        emit notificationShown(titleFor(severity), message);
        break;
    }
}

void ErrorHandler::reportInfo(const QString& msg)     { report(msg, Info); }
void ErrorHandler::reportWarning(const QString& msg)  { report(msg, Warning); }
void ErrorHandler::reportError(const QString& msg)    { report(msg, Error); }
void ErrorHandler::reportCritical(const QString& msg) { report(msg, Critical); }

void ErrorHandler::showToast(const QString& message, ErrorSeverity severity)
{
    // 严重级别对应强调色
    QColor accent;
    switch (severity) {
    case Info:    accent = Brand::Info;    break;
    case Warning: accent = Brand::Warning; break;
    default:      accent = Brand::Info;    break;
    }

    auto* toast = new ToastWidget(message, accent, nullptr);
    toast->show();

    // 定位到右下角
    QRect anchor;
    if (m_toastParent && m_toastParent->isVisible()) {
        anchor = m_toastParent->geometry();
    } else if (auto* screen = QGuiApplication::primaryScreen()) {
        anchor = screen->availableGeometry();
    } else {
        anchor = QRect(0, 0, 1920, 1080);
    }

    const int margin = 24;
    const int x = anchor.right() - toast->width() - margin;
    const int y = anchor.bottom() - toast->height() - margin;
    toast->move(x, y);
    toast->appear();
}
