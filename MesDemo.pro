QT       += core gui network sql

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    cacheddata.cpp \
    enhancedmesinterface.cpp \
    filewriterworker.cpp \
    main.cpp \
    settings.cpp

HEADERS += \
    cacheddata.h \
    enhancedmesinterface.h \
    filewriterworker.h \
    settings.h

FORMS +=

TRANSLATIONS += \
    MesDemo_zh_CN.ts
CONFIG += lrelease
CONFIG += embed_translations

# 自动复制config.ini到构建输出目录
CONFIG(debug, debug|release) {
    DESTDIR = ./debug
} else {
    DESTDIR = ./release
}

# 复制config.ini到目标目录
COPIES += ConfigFile
ConfigFile.files = config.ini
ConfigFile.path = $$DESTDIR

# Windows下清理临时文件
win32: CONFIG(debug, debug|release) {
    QMAKE_POST_LINK += del /f /q $$OUT_PWD/debug/tmp*.* &
}

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
