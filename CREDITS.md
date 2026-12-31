# 来源与署名

- CrowdPose 的 [加载工具](src/loader.h) 沿用本项目本地 EDF6HavokMultithread 0.1.2 的基础代码。独立 Havok 插件和其测试工程未收入本仓库。源文件保留原有归属注释。
- 感谢 hajisensai 的 edf6-all-forces 研究，包括 [Havok 多线程](https://github.com/hajisensai/edf6-all-forces/blob/b2961754a2e7b3ee27b1b7ef4d49d498726f11a9/docs/havok-mt-re.md)、[骨骼与物理计算](https://github.com/hajisensai/edf6-all-forces/blob/e5dfba92661bbd87ff1617df2422431b55037cb6/docs/steel-tide-solve.md)、[加载时间](https://github.com/hajisensai/edf6-all-forces/blob/c3e31e65097e40a62349cd87ce268ce4c07b20a9/docs/re/loadtime-re.md) 以及[技术说明](research.md)所列的对象更新与场景调度资料。[上游许可与归属](https://github.com/hajisensai/edf6-all-forces/blob/443fdf69e0943247e4c2d7487f3c98f6cc49ca49/README.md#license-and-credits)说明其自有代码及文档采用 GPL-3.0-or-later，2026 年 12 月 16 日前已发布的版本保留 MIT 许可。
- [可见性处理](src/visibility.h) 的研究参考来自 momotori01 的 [EDF6 VR 项目](https://github.com/momotori01/EARTH-DEFENSE-FORCE-6-VR-MOD/blob/ca52afb857d428da7dbde80d3409af797c9c7ddf/source/_VRDEV/EDF6VR/src/umbra_properties.h)。[上游许可](https://github.com/momotori01/EARTH-DEFENSE-FORCE-6-VR-MOD/blob/ca52afb857d428da7dbde80d3409af797c9c7ddf/LICENSE)。
- [兼容性识别](src/swarm_compat.h) 针对 Paniti-T 的 [EDF6SwarmPerf 1.0.1](https://github.com/Paniti-T/EDF6-Plugins/blob/714e787c90492e1aa38855dd463e5522d1201225/EDF6SwarmPerf/SwarmPerf.cpp)。[上游 MIT 许可](https://github.com/Paniti-T/EDF6-Plugins/blob/714e787c90492e1aa38855dd463e5522d1201225/LICENSE)。标准回归不需要额外安装该插件。

以上外部项目仅列作研究或兼容性参考，未附其源码和二进制。许可说明仅适用于相应上游材料。源码中的相对地址和短指纹用于匹配支持的游戏版本。[矩阵转置代码](src/transpose082.h)所用的 74 字节指令对应[本项目汇编源文件](tests/piece082.S)。
