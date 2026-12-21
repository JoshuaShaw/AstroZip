# MSIX 开发签名信任修正

0x800B0109 表示安装器不信任签名证书。打包和签名已成功，但仅导入
CurrentUser\TrustedPeople 不满足这台机器的 MSIX 部署校验。

修正后首次安装仅为导入确切的开发签名公开证书请求管理员权限，导入位置是
LocalMachine\TrustedPeople，不是 Trusted Root。辅助脚本校验证书指纹、主体、
有效期、代码签名用途与非 CA 属性。私钥保持在原用户的个人证书存储中，不导出。
证书信任成功后，原进程继续为当前用户注册身份包；无需提权运行整个 GUI。

覆盖源码后可直接复制 tools/install_shell.ps1 与 tools/trust_shell_certificate.ps1
到 build/Release，再用 Windows PowerShell 运行 install_shell.ps1。
CMakeLists.txt 也会在以后构建／安装时部署两个脚本。

Remove 模式卸载身份包，但仍保留开发证书；不自动删除可能被其他测试版本使用的证书。
正式发行应采用可信发布签名，本方案仅用于本地开发测试。
