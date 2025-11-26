# GoodSync - 跨平台文件同步工具


一个功能完善的跨平台文件同步工具，支持单向/双向同步、版本控制、冲突解决和定时任务。

## 课程信息

- **课程**: 操作系统课程设计
- **项目**: GoodSync 文件同步与备份系统
- **完成时间**: 2025年11月

## Gitee仓库地址

**项目地址**: https://gitee.com/wangnianx/good-sync

## 版本控制说明

本项目使用Git进行版本控制，采用分支管理模式：
- **master**: 主线稳定版本
- **project**: 项目集成分支
- **dev-xxx**: 各模块开发分支

详细的版本控制流程请参考项目提交历史和分支记录。

## 主要特性

### 核心功能
单向同步：源目录 → 目标目录
双向同步：自动检测并同步双向变更（不传播删除）
冲突解决：支持三种策略（较新优先/保留源/保留目标）
版本控制：自动备份覆盖/删除的文件到 `.versions` 目录
差异预览：同步前预览将要执行的操作
定时任务：支持周期性自动同步或每日固定时间执行

### 高级功能
增量同步：仅同步变更的文件
并发处理：多线程提升大量文件同步速度
版本恢复：从历史备份恢复文件
任务管理：保存/加载同步配置
过滤规则：支持文件大小、修改时间、后缀名过滤
同步报告：生成详细的同步日志和CSV报告
GUI右键菜单：快速访问备份目录和恢复文件

## 平台支持

- Linux
- Windows

## 安装与编译

### Linux

```bash
# 安装依赖
sudo apt install build-essential cmake qt6-base-dev

# 编译
mkdir build && cd build
cmake ..
make -j4

# 运行
./fsync_gui      # GUI版本
./fsyncpro --help # 命令行版本
```

### Windows

详细步骤请查看 [WINDOWS_BUILD.md](WINDOWS_BUILD.md)

**快速开始**：
1. 安装 Qt 6.x 
2. 使用 Qt Creator 打开 `CMakeLists.txt`
3. 点击 "Build" 编译
4. 点击 "Run" 运行

## 使用方法

### GUI界面

1. **创建任务**
   - 点击"编辑"按钮
   - 设置源目录和目标目录
   - 配置同步模式（单向/双向）
   - 设置版本保留天数
   - 可选：配置定时任务

2. **运行同步**
   - 在任务列表中选择任务
   - 点击"运行"按钮
   - 查看同步进度和详情

3. **恢复文件**
   - 方式1：点击"恢复版本"按钮，选择备份文件
   - 方式2：在"同步详情"表格中右键文件，选择"恢复此文件"

### 命令行

```bash
# 单向同步
./fsyncpro -s /path/to/source -t /path/to/target

# 双向同步
./fsyncpro -s /path/to/left -t /path/to/right -m two -c newer

# 启用版本控制（保留7天）
./fsyncpro -s /path/to/source -t /path/to/target --version-keep-days 7

# 运行已保存的任务
./fsyncpro -R task_name

# 恢复备份文件
./fsyncpro --restore /path/to/backup.bak --to /path/to/target

# 查看帮助
./fsyncpro --help


### 主界面
- 简洁的任务管理
- 快速同步区
- 实时进度显示
- 多标签页（同步详情/冲突/日志）

### 特色功能
- **现代化UI**：扁平设计、圆角按钮、绿色主题
- **表格斑马纹**：易于阅读的交替行颜色
- **右键菜单**：快速访问备份和恢复功能
- **智能提示**：完善的Tooltip和占位文本

## 配置文件

### 任务配置 (tasks/*.json)

```json
{
  "taskName": "MyTask",
  "source": "/path/to/source",
  "target": "/path/to/target",
  "two_way": 0,
  "strategy": 0,
  "schedule": "manual",
  "versionKeepDays": 7,
  "filters": "",
  "ignore_hidden": 0
}
```

### 系统配置

- **Linux**: `~/.config/GoodSync/GoodSyncApp.conf`
- **Windows**: `C:\Users\<用户>\AppData\Local\GoodSync\GoodSyncApp\`

## API文档

### 冲突策略

- `CONFLICT_NEWER (0)`: 保留较新的文件
- `CONFLICT_LEFT (1)`: 总是保留左侧（源）
- `CONFLICT_RIGHT (2)`: 总是保留右侧（目标）

### 备份命名规则

```
<原文件名>.<YYYYmmdd-HHMMSS>.bak
```

例如：`document.txt.20251121-094500.bak`

### 版本清理

- 自动删除超过 `versionKeepDays` 天数的旧备份
- 在每次创建新备份时触发清理

## 技术栈

- **语言**: C11, C++17
- **GUI框架**: Qt 6 (Widgets)
- **构建系统**: CMake 3.16+
- **线程**: 
  - Linux: pthreads
  - Windows: Native Windows Threads
- **文件操作**:
  - Linux: POSIX API
  - Windows: Win32 API

## 项目依赖

### 必需依赖
- **C/C++ 编译器**
  - Windows: MinGW GCC 8.1+ 或 MSVC 2019+
  - Linux: GCC 7.0+ 或 Clang 8.0+
- **CMake**: 3.16或更高版本
- **Qt6**: 6.5.0或更高版本（仅GUI需要）
  - Qt6::Core
  - Qt6::Widgets
  - Qt6::Gui

### 可选依赖
- **Git**: 用于版本控制和源码管理
- **Make**: Linux下使用（或ninja）

### 运行时依赖
- **线程库**
  - Linux: libpthread (通常系统自带)
  - Windows: 无额外依赖

## 部署说明

### Linux部署

1. **安装依赖包**
   ```bash
   # Ubuntu/Debian
   sudo apt update
   sudo apt install build-essential cmake qt6-base-dev
   
   # CentOS/RHEL
   sudo yum install gcc gcc-c++ cmake qt6-qtbase-devel
   ```

2. **克隆项目**
   ```bash
   git clone https://gitee.com/wangnianx/good-sync.git
   cd goodsync
   ```

3. **编译安装**
   ```bash
   mkdir build && cd build
   cmake ..
   make -j$(nproc)
   sudo make install  # 可选，安装到系统路径
   ```

4. **运行**
   ```bash
   ./fsync_gui      # GUI版本
   ./fsyncpro --help # CLI版本
   ```

### Windows部署

1. **安装Qt环境**


2. **获取项目源码**
   - 方式1: 从Gitee克隆
     ```cmd
     git clone https://gitee.com/wangnianx/good-sync.git
     ```
   - 方式2: 下载源码压缩包并解压

3. **使用Qt Creator编译**
   - 打开Qt Creator
   - File → Open File or Project
   - 选择 `CMakeLists.txt`
   - 选择MinGW编译器
   - 点击"Configure Project"
   - 点击左下角"Build"按钮编译

4. **运行程序**
   - 编译完成后，在 `build/` 目录找到可执行文件
   - 双击 `fsync_gui.exe` 运行GUI
   - 或在cmd中运行 `fsyncpro.exe`



## 项目团队

本项目采用5人团队协作开发模式：

| 角色 | 职责 |
|------|------|
| CMO（架构师） | 设计软件框架、编写编译脚本 |
| 项目经理 | 分支管理、代码审查、进度协调 |
| 开发者1 | 核心引擎模块（diff.c, dir.c, file.c） |
| 开发者2 | 线程池和配置（pthread_pool.c, config.c） |
| 开发者3 | GUI界面（mainwindow.cpp等） |





