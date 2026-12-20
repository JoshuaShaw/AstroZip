# 1.3.7 源码专项许可检查结果

检查日期：2026-12-20。对象为本地 1.3.7 的 rANS、位重排、预测和 CRC 源文件；不是对所有互联网代码的穷尽扫描，也不含 Windows 二进制实际依赖审核。

实际发现：位重排的 8x8 转置与 Bitshuffle 的 TRANS_BIT_8X8 具有相同三步结构、掩码、移位和异或运算。不能仅由这种匹配证明历史上直接复制，但可以保守保留上游 MIT 声明。已在本包代码注释、THIRD_PARTY_NOTICES.md 和 licenses/bitshuffle-MIT.txt 中加入归属和完整文本。不宣称整个 Bitshuffle 库被打包或链接，也不把整个函数归为上游原创。

rANS 已对照 Fabian Giesen 的 public-domain rans_byte.h：基础递推和字节归一化对应同一构造，AZ 的表结构、频率处理和校验不同。记录为本次对照参考，不虚构历史改编关系。预测和 CRC 的有限来源检索没有定位到其它具体受限代码；CRC 的标准多项式或相同 API 名称不能单独证明代码复制。

结论：本次专项检查未发现要求 AstroZip 改为 GPL 的具体冲突。保留已识别的 MIT 声明后，可以继续准备 MIT 源码发布；不再把这四项笼统写成“尚未检查”，同时不承诺“全部代码绝无任何第三方权利”。详见 Source-Provenance.md 的范围说明。

本包合并到项目根目录即可，包含 LICENSE、THIRD_PARTY_NOTICES.md、两份检查记录、Bitshuffle MIT 文本，以及只增加注释的 src/block_transforms.hpp。针对 1.3.7，若该文件已有本地功能修改，请仅合并新增归属注释，不直接覆盖修改。此前准备包的来源记录和第三方说明以本包文件为准；历史检查报告不修改。

代码验证：去掉 C++ 注释后，与原始 1.3.7 文件的完整文本一致；无算法、参数、格式或 CMake 变化。不需要为本次注释更新重新编译现有 EXE；未来发布二进制时也应随包交付适用声明。

引用：
- https://github.com/kiyo-masui/bitshuffle/blob/master/src/bitshuffle_core.c
- https://github.com/kiyo-masui/bitshuffle/blob/master/LICENSE
- https://github.com/rygorous/ryg_rans/blob/master/rans_byte.h
- https://www.rfc-editor.org/rfc/rfc3720.html#appendix-B
- https://intel.github.io/SDM/instruction/CRC32.html
