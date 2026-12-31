# EDF6CrowdPose 0.9.9

《地球防卫军 6》Windows x64 大规模战斗性能优化插件。主要处理敌群动画与骨骼更新、碰撞查询、范围攻击、粒子和渲染提交。

**0.9.9 是候选版，已通过离线回归，待实机测试。** 0.9.8 有实机测试记录。0.9.9 的实际帧率、长时间稳定性和联机表现尚未验证。新增的 HangWatch 可记录主循环停滞，不能据此断定死锁或声称卡顿已修复。

[技术说明](research.md) · [离线验证摘要](evidence/README.md) · [来源与署名](CREDITS.md)

## 从源码构建

在游戏目录外的独立工作目录使用 PowerShell。需要 Windows x64、支持 AVX 的 CPU 与系统、MSYS2 UCRT64 的 GCC 工具链。仅编译插件可在仓库根目录执行以下命令。

```powershell
$tc = 'C:\msys64\ucrt64\bin'  # 按实际安装位置修改
$env:Path = "$tc;$env:Path"
& "$tc\g++.exe" -std=c++20 -O3 -ffp-contract=off -Wall -Wextra -Werror -static -m64 '-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat' -shared src/plugin.cpp -o Mods/Plugins/EDF6CrowdPose.dll
```

## 离线测试

需要 Python 3、Direct3D 11 WARP，以及自行提供的 Steam x64 版 EDF.dll 和同目录下的 umbra_sandlot.dll。请先核对[文件指纹](evidence/README.md)。以下命令在源码目录内生成测试文件。保持 Python 断言开启。

```powershell
$game = 'D:\Games\EARTH DEFENSE FORCE 6\EDF.dll'  # 改为本机路径
./build.ps1 -Toolchain $tc -GameDLL $game
./verify-099.ps1 -Toolchain $tc -GameDLL $game -Python python.exe
```

第一步重新编译插件并运行基础和渲染测试。第二步检查停滞记录、E602 对象提交、范围攻击属性表和碰撞扫掠。测试在独立进程中使用本机文件，不启动游戏。测试报告写入本地 build 和 evidence 目录。

## 配置

| 配置 | 用途 |
| --- | --- |
| [Combat](profiles/Combat/EDF6CrowdPose.ini) | 开启诊断和停滞观察，适合排查问题。 |
| [Quiet](profiles/Quiet/EDF6CrowdPose.ini) | 关闭诊断和观察线程，适合比较帧率。 |

两种配置使用同一份 DLL。Mods/Plugins 下的 INI 和 profiles/Test 供离线回归使用。使用 EDFModLoader 进行实机测试时，请先退出游戏并备份旧版，搭配上表中选定的同名 INI。不要把整个源码目录复制到游戏目录。

可用 `python -B observer099.py EDF6CrowdPose.log` 查看最近一次启动的分段统计，或用 `python -B observer099.py EDF6CrowdPose.hang.log` 查看观察记录。暂停、切窗或读盘也可能触发记录。仓库不提供游戏文件、预编译 DLL 或其他插件。
