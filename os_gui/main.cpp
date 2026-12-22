#include "mainwindow.h"
#include "backend_adapter.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Chinese, QLocale::China));
    QTranslator standardButtons;
    if (standardButtons.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        a.installTranslator(&standardButtons);
    BackendAdapter backend;
    MainWindow w;

    // 前端所有操作请求统一交给 Adapter。
    QObject::connect(&w, &MainWindow::actionRequested,
                     &backend, &BackendAdapter::handleAction);

    // Adapter 返回的完整状态和各种操作结果，交给对应的前端方法显示。
    QObject::connect(&backend, &BackendAdapter::snapshotChanged,
                     &w, &MainWindow::setSnapshot);
    QObject::connect(&backend, &BackendAdapter::commandOutput,
                     &w, &MainWindow::appendCommandOutput);
    QObject::connect(&backend, &BackendAdapter::fileContentReady,
                     &w, &MainWindow::showFileContent);
    QObject::connect(&backend, &BackendAdapter::fileSaveFinished,
                     &w, &MainWindow::acknowledgeFileSave);
    QObject::connect(&backend, &BackendAdapter::programCreationFinished,
                     &w, &MainWindow::acknowledgeProgramCreation);
    QObject::connect(&backend, &BackendAdapter::configurationFinished,
                     &w, &MainWindow::acknowledgeConfiguration);

    // 连接建立后初始化真实后端，让初始化快照能被窗口接收。
    w.setPreviewMode(false);
    backend.init();
    w.show();
    return QApplication::exec();
}
