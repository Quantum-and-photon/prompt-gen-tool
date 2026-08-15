#include <QApplication>
#include <QSharedMemory>
#include <QMessageBox>
#include <QProcess>
#include <QDebug>
#include "MainWindow.h"
#include "core/AppContext.h"
#include "core/ConfigManager.h"
#include "core/UpdateService.h"
#include "core/Logger.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("PromptGenTool");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("PromptGen");

    // 单实例锁
    QSharedMemory singleLock("PromptGenTool_SingleInstance");
    if (!singleLock.create(1)) {
        QMessageBox::information(nullptr, "提示",
            "应用程序已在运行中。");
        return 0;
    }

    // 初始化全局上下文（配置 + 数据库 + LLM 客户端 + 业务服务）
    AppContext::instance().initialize();
    Logger::instance().info("Main", QStringLiteral("[DIAG] AppContext::initialize 完成"));

    Logger::instance().info("Main", QStringLiteral("[DIAG] MainWindow 构造前"));
    MainWindow window;
    Logger::instance().info("Main", QStringLiteral("[DIAG] MainWindow 构造后"));
    // 恢复窗口状态
    auto geometry = ConfigManager::instance().windowGeometry();
    if (!geometry.isEmpty())
        window.restoreGeometry(geometry);
    Logger::instance().info("Main", QStringLiteral("[DIAG] window.show 前"));
    window.show();
    Logger::instance().info("Main", QStringLiteral("[DIAG] window.show 后"));

    int ret = app.exec();

    // ---- 退出时应用暂存的更新（原地替换） ----
    auto* updater = UpdateService::instance();
    if (updater->hasStagedUpdate()) {
        QString error;
        if (updater->applyUpdateInPlace(&error)) {
            Logger::instance().info("Update",
                QStringLiteral("退出时已应用更新: %1").arg(updater->stagedPath()));
            // 用户请求了重启 → 启动新版本
            if (updater->restartRequested()) {
                QProcess::startDetached(QCoreApplication::applicationFilePath());
            }
        } else {
            Logger::instance().error("Update",
                QStringLiteral("退出时应用更新失败: %1").arg(error));
        }
    }

    return ret;
}
