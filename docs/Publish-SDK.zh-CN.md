# 发布独立 SDK 1.0.0

本次 SDK 三平台已通过构建。现有工作流需要区分应用标签 `v...` 和 SDK 标签 `sdk-v...`，
所以先覆盖此补丁并提交；补丁只改发布工作流和说明，不改库代码，不用本地重新编译。

```powershell
git add -- .github/workflows/build.yml docs/Release-SDK-1.0.0.md docs/Publish-SDK.zh-CN.md
git commit -m "Add independent SDK release workflow"
git push origin main
```

等本次 main 构建通过，再给当前提交创建新 SDK 标签：

```powershell
git tag -a sdk-v1.0.0 -m "AstroZip Codec SDK 1.0.0 preview"
git push origin sdk-v1.0.0
```

SDK 标签构建完成后，`Assemble SDK release draft` 会自动核对并汇总三个 SDK 归档及
合并校验文件，创建 Draft + Pre-release。应用的草稿发布 job 在 SDK 标签下会跳过，这是正常的。

到 https://github.com/JoshuaShaw/AstroZip/releases 编辑 **AstroZip Codec SDK 1.0.0** 草稿，
检查 tag 是 sdk-v1.0.0、勾选 Pre-release，然后点击 Publish release。
附件共四个：Windows ZIP、Linux tar.gz、Mac ARM64 tar.gz、合并 SHA256SUMS。
GitHub 自动附加的 Source code 是此标签的完整匹配源码。

SDK 有独立版本和标签，不覆盖应用 preview.4。不要把 SDK 标签指向补丁前的旧工作流提交；
新标签执行的是它所指向提交的工作流，旧版本会把 SDK 标签错误当作应用版本来打包。
本次不会自动公开发布，需要最后在 Release 草稿里点击发布。
