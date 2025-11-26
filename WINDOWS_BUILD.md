# Windows 编译指南

项目使用条件编译（`#ifdef _WIN32`）为Windows和Linux提供了不同的实现。

---

## Windows 环境要求

### 必需软件

1. **Qt 6.x**
   - 下载：https://www.qt.io/download-qt-installer
   - 选择：Qt 6.5+ with MinGW 或 MSVC 编译器
   - 组件：Qt Widgets, CMake Tools

2. **CMake 3.16+**
   - 下载：https://cmake.org/download/
   - 添加到系统PATH

3. **C/C++ 编译器**（二选一）
   - **选项A：MinGW-w64**（推荐，Qt自带）
     - Qt安装器会包含MinGW
   - **选项B：Microsoft Visual Studio 2019+**
     - 安装 "Desktop development with C++" 工作负载

4. **Git**（可选，用于获取源码）
   - 下载：https://git-scm.com/download/win

---

## 编译步骤

### 方法1：使用Qt Creator（推荐新手）

1. **打开项目**
   ```
   启动 Qt Creator
   File -> Open File or Project
   选择：CMakeLists.txt
   ```

2. **配置构建**
   - 选择 Kit：Desktop Qt 6.x.x MinGW 64-bit
   - 构建目录：自动生成或选择 `build/`

3. **编译**
   ```
   Build -> Build All (Ctrl+B)
   ```

4. **运行**
   ```
   Build -> Run (Ctrl+R)
   ```

### 方法2：命令行编译

#### 使用 MinGW

1. **打开 Qt 命令提示符**
   ```
   开始菜单 -> Qt -> 6.x.x -> MinGW 11.2 (64-bit) -> Qt 6.x.x (MinGW 11.2 64-bit)
   ```

2. **进入项目目录**
   ```cmd
   cd C:\path\to\GoodSync
   ```

3. **创建构建目录**
   ```cmd
   mkdir build
   cd build
   ```

4. **生成构建文件**
   ```cmd
   cmake .. -G "MinGW Makefiles"
   ```

5. **编译**
   ```cmd
   mingw32-make -j4
   ```

#### 使用 Visual Studio

1. **打开 "x64 Native Tools Command Prompt for VS 2019"**

2. **进入项目目录**
   ```cmd
   cd C:\path\to\GoodSync
   ```

3. **配置环境变量**（指向Qt安装路径）
   ```cmd
   set Qt6_DIR=C:\Qt\6.5.0\msvc2019_64\lib\cmake\Qt6
   set PATH=C:\Qt\6.5.0\msvc2019_64\bin;%PATH%
   ```

4. **创建构建目录**
   ```cmd
   mkdir build
   cd build
   ```

5. **生成VS解决方案**
   ```cmd
   cmake .. -G "Visual Studio 16 2019" -A x64
   ```

6. **编译**
   ```cmd
   cmake --build . --config Release
   ```

---

## 生成的可执行文件

编译成功后，在 `build/` 目录下会生成：

- `fsyncpro.exe` - 命令行工具
- `fsync_gui.exe` - 图形界面程序

### 运行GUI

```cmd
cd build
fsync_gui.exe
```

### 运行CLI

```cmd
fsyncpro.exe --help
```

---

## 🔧 Windows特定功能

项目针对Windows平台提供了以下适配：

1. **文件操作**
   - 使用 `CopyFile()`, `MoveFileEx()`, `DeleteFileA()` 等Windows API
   - 支持Windows路径分隔符（`\`）

2. **多线程**
   - 使用 Windows线程API：`CreateThread()`, `WaitForSingleObject()`
   - 互斥锁：`CreateMutex()`, `ReleaseMutex()`
   - 事件对象：`CreateEvent()`, `SetEvent()`

3. **文件属性**
   - 使用 `GetFileAttributesEx()` 获取文件信息
   - 支持Windows文件时间戳

4. **目录操作**
   - 使用 `_mkdir()` 创建目录
   - 使用 `_findfirst()`, `_findnext()` 遍历目录

---

## 配置文件位置

Windows下，配置文件存储在：
```
C:\Users\<用户名>\AppData\Local\GoodSync\GoodSyncApp\
```

任务文件存储在：
```
<应用程序目录>\tasks\*.json
```

---

## Windows样式优化

QSS样式在Windows上完全兼容，包括：
- 圆角按钮
- 渐变进度条
- 自定义滚动条
- 表格斑马纹

---

## 常见问题

### Q1: 找不到Qt库
**解决方案**：
```cmd
set Qt6_DIR=C:\Qt\6.5.0\<compiler>\lib\cmake\Qt6
```
将路径替换为实际的Qt安装位置。

### Q2: 编译错误：未找到Windows.h
**解决方案**：
- 确保使用 "x64 Native Tools Command Prompt" 或 MinGW命令提示符
- 检查SDK是否安装（VS安装器中的Windows SDK）

### Q3: 运行时找不到DLL
**解决方案**：
```cmd
# 方法1：将Qt的bin目录添加到PATH
set PATH=C:\Qt\6.5.0\mingw_64\bin;%PATH%

# 方法2：使用windeployqt工具
cd build
windeployqt fsync_gui.exe
```

### Q4: 中文乱码
**解决方案**：
- 确保源码文件使用UTF-8编码
- CMake已配置UTF-8支持（项目已配置）


---

## 性能优化

Windows Release编译：
```cmd
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

使用优化标志：
```cmd
cmake .. -DCMAKE_CXX_FLAGS="/O2 /GL" -DCMAKE_EXE_LINKER_FLAGS="/LTCG"
```


## 验证安装

编译完成后，验证功能：

```cmd
# 测试CLI
fsyncpro.exe -s "C:\test1" -t "C:\test2" -g

# 测试GUI
fsync_gui.exe
```

在GUI中：
1. 创建新任务
2. 选择源和目标目录
3. 点击"运行"测试同步功能
4. 检查备份功能（.versions目录）
5. 测试恢复功能


