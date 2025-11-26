# 检测操作系统
ifeq ($(OS),Windows_NT)
    # Windows 
    CC = gcc
    CXX = g++
    RM = del /Q
    TARGET = fsyncpro.exe
    GUITARGET = fsync_gui.exe
    CFLAGS = -Wall -g -DWIN32 -I src/core
    CXXFLAGS = -Wall -g -DWIN32 -I src/core
    LDFLAGS = -lws2_32
    QT_MOC = moc
    QT_UIC = uic
else
    # Linux
    CC = gcc
    CXX = g++
    RM = rm -f
    TARGET = fsyncpro
    GUITARGET = fsync_gui
    CFLAGS = -Wall -g -pthread -DLINUX -I src/core
    CXXFLAGS = -Wall -g -DLINUX -I src/core
    LDFLAGS = -pthread
    QT_MOC = moc-qt5
    QT_UIC = uic-qt5
endif

# 源文件列表
CORE_SRCS = src/main.c src/core/dir.c src/core/file.c src/core/diff.c src/core/log.c src/core/pthread_pool.c src/core/utils.c
CORE_OBJS = $(CORE_SRCS:.c=.o)
GUI_UIS = src/gui/mainwindow.ui
GUI_MOCS = src/gui/mainwindow.moc
GUI_SRCS = src/gui/mainwindow.cpp $(GUI_MOCS)
GUI_OBJS = $(GUI_SRCS:.cpp=.o)

# Qt配置
QT_CFLAGS = $(shell $(if $(OS),qmake -query QT_INSTALL_HEADERS,pkg-config --cflags Qt5Widgets))
QT_LIBS = $(shell $(if $(OS),echo "-lQt5Widgets -lQt5Core -lQt5Gui",pkg-config --libs Qt5Widgets))

all: $(TARGET) $(GUITARGET)

# 编译核心程序
$(TARGET): $(CORE_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# 编译Qt界面程序
$(GUITARGET): $(GUI_OBJS) $(CORE_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS) $(QT_LIBS)

# 生成Qt元对象文件
$(GUI_MOCS): src/gui/mainwindow.h
	$(QT_MOC) $< -o $@

# 生成Qt界面代码
src/gui/ui_mainwindow.h: $(GUI_UIS)
	$(QT_UIC) $< -o $@

# 编译C文件
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 编译C++文件
src/gui/%.o: src/gui/%.cpp src/gui/ui_mainwindow.h
	$(CXX) $(CXXFLAGS) $(QT_CFLAGS) -c $< -o $@

# 清理
clean:
	$(RM) $(TARGET) $(GUITARGET)
	$(RM) $(CORE_OBJS) $(GUI_OBJS)
	$(RM) $(GUI_MOCS) src/gui/ui_mainwindow.h
	$(RM) sync.log sync_config.ini
