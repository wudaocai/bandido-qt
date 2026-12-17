# 隧道大逃亡

C++17 和 Qt 6 Widgets 桌面卡牌游戏，支持 1 至 4 人在同一台电脑上轮流操作。可选择班迪多、抓住班迪妲、帮助班迪妲逃脱和恋人大逃亡。

拖动手牌到桌面，拖动时按右键旋转。悬停在特殊牌上可查看效果。使用地图移除卡牌时，红框会标出无法连回囚室的区域。

## 从源码运行

安装 CMake 3.22 或更高版本、Qt 6.8 或更高版本（Core、Gui、Widgets、Test），以及匹配的 C++17 编译器。可以用 Qt Creator 打开 game/CMakeLists.txt，选择桌面套件，构建并运行 bandido。开发环境使用 Windows、Qt 6.10.2 和 MinGW 13.1 64 位。

在已配置 Qt、编译器和 Ninja 的终端里也可以执行以下命令。

~~~sh
cmake -S game -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bandido
~~~

运行时请保留 game/assets 目录，部分图片从源码路径加载。

## 项目说明

这是非官方课程练习，采用兼容牌组。卡牌矩阵数据来源和字体许可见 [game/licenses](game/licenses)。本仓库从已有的 0.6.5 项目分阶段导入，提交时间记录整理与验证过程，早期开发没有使用 Git。
