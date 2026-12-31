# GitHub 发布，Release，与 CI/CD 学习文档

> 对应仓库：`https://github.com/03white/flowGraph`
> 适用版本：FGS 1.7.0，macOS Apple Silicon + Windows x64 自动发布
>
> **目录说明，2026-12-31，**：客户端工程位于 `fgs-client/`，后端服务位于 `fgs-service/`；工作流中客户端相关步骤已设置 `working-directory: fgs-client`，服务端步骤设置 `working-directory: fgs-service`。

---

## 1. 开源软件 Release 里的“版本”是怎么来的？

GitHub 上常见的 Release 不是 git 分支，而是：

```
git 提交 commit
   │
   ├── 分支 main ── 平时开发提交
   │
   └── 标签 tag 如 v1.7.0── 人为标记的“发布点”
              │
              └── GitHub Release 把 tag 变成发布页 + 附件
                       ├── 标题：v1.7.0
                       ├── 说明：Release Notes 更新内容
                       └── 附件 Assets：FGS-1.7.0-macOS-arm64.dmg、SHA256SUMS.txt
```

### 1.1 三个关键概念

- **tag，标签，**：指向某个 commit 的不可变指针，例如 `v1.7.0`、`v1.0.1`。通常遵循语义化版本 `v主版本.次版本.修订号`。
- **Release，发布，**：GitHub 在 tag 基础上生成的发布页面，可以写更新日志、上传编译好的安装包/压缩包。用户下载的就是 Release 里的 Assets。
- **Assets，附件，**：编译产物，例如 `.dmg`、`.exe`、源码压缩包、校验文件。

### 1.2 两种创建方式

| 方式 | 操作 | 特点 |
|---|---|---|
| 手动 | GitHub 网页 → Releases → Draft a new release → 选 tag → 上传附件 | 简单，但每次要人肉编译上传 |
| **自动，本项目采用，** | 本地只 `git tag` + `git push`，GitHub Actions 自动编译并创建 Release + 上传 DMG | 可重复、可追溯、不会忘传附件 |

---

## 2. 本项目 CI/CD 总览

项目中新增了两个 GitHub Actions 工作流：

```
.github/workflows/
├── ci.yml        # CI：push/PR 时验证代码能编译 mac + windows
└── release.yml   # CD：推送 v* 标签时构建 macOS arm64 DMG 与 Windows x64 安装包并自动创建 Release
```

### 2.1 CI 与 CD 的区别

- **CI，持续集成 Continuous Integration，**：每次提交/PR 自动编译、检查，尽早发现“代码推上去却编不过”的问题。对应 `ci.yml`，不生成正式发布页。
- **CD，持续交付/部署 Continuous Delivery/Deployment，**：在发布节点，tag，自动构建产物并发布。对应 `release.yml`。

### 2.2 `release.yml` 执行流程

触发条件：`push tag v*`，或手动在 Actions 页面点 `Run workflow`。

```
push tag v1.7.0
  ├─ macos-build macos-15 / Apple Silicon，working-directory: fgs-client
  │    ├─ actions/checkout@v4
  │    ├─ jurplel/install-qt-action@v4        安装 Qt 6.9.0 macOS desktop
  │    ├─ cmake --preset macos-clang-ninja + cmake --build --preset macos-clang-ninja-release
  │    ├─ scripts/package_macos.sh --preset macos-clang-ninja-release --skip-build
  │    └─ upload-artifact: FGS-macOS-arm64 fgs-client/dist/DMG
  ├─ windows-build windows-2022，working-directory: fgs-client
  │    ├─ actions/checkout@v4
  │    ├─ jurplel/install-qt-action@v4        安装 Qt 6.9.0 win64_msvc2022_64
  │    ├─ choco install innosetup             安装 Inno Setup 6
  │    ├─ cmake --preset windows-msvc-vs2022 + cmake --build --preset windows-msvc-vs2022-release
  │    ├─ scripts/package_windows.ps1 -Preset windows-msvc-vs2022-release
  │    │     ├─ windeployqt 部署 Qt 运行库/插件 + 下载 vc_redist.x64.exe
  │    │     ├─ 生成 dist/FGS-1.7.0-win64-portable.zip
  │    │     ├─ ISCC 编译 dist/FGS-1.7.0-win64-setup.exe
  │    │     └─ 生成 dist/SHA256SUMS-windows.txt
  │    └─ upload-artifact: FGS-Windows-x64 setup.exe + portable.zip + 校验
  └─ publish ubuntu-latest，needs 两个构建 job，仅 tag 触发
       ├─ download-artifact 汇总所有产物到 dist/
       ├─ sha256sum 生成统一 dist/SHA256SUMS.txt
       └─ softprops/action-gh-release@v2      创建/更新 GitHub Release 并上传全部 Assets
```

关键点说明：

- **`permissions: contents: write`**：自动创建 Release 需要写权限；使用 GitHub 自动注入的 `secrets.GITHUB_TOKEN`，不需要自己配置 token。
- **`generate_release_notes: true`**：GitHub 自动根据上个 tag 到当前 tag 的 PR/commit 生成 Release 说明；也可以改成手写 `body_path` 文件。
- **`if: startsWith(github.ref, 'refs/tags/v')`**：手动 `workflow_dispatch` 运行时只构建并上传 Artifact，不创建 Release；只有推送 tag 时才创建。
- **Qt 版本**：CI 使用官方 Qt 6.9.0，动态库，与本地 vcpkg 静态 Qt 不同，所以 `package_macos.sh` 增加了一步：若检测到主程序链接了 `@rpath/Qt*` 且存在 `macdeployqt`，就用 `macdeployqt` 把 Qt Framework/插件打进 `.app`，随后再 ad-hoc 签名。
- **`macos-15` + `CMAKE_OSX_ARCHITECTURES=arm64`**：保证发布产物是 Apple Silicon 版本，与发布策略一致。

### 2.3 `ci.yml` 执行流程

触发条件：`push main`、`pull_request main`、手动触发。

- `build-macos`，`fgs-client`：macos-15 上装 Qt、编译 `fgs-core`/`fgs-app`/`FGS`/`fgs-tests`、检查 `.app` 存在、`lipo -archs`、读取 `Info.plist` 版本号；
- `build-windows`，`fgs-client`：windows-2022，自带 VS 2022 工具链，上装 Qt 6.9.0 MSVC 2022 x64、CMake 编译、`windeployqt` 部署并检查 `qwindows.dll` 是否存在；
- `service`，`fgs-service`：ubuntu-latest 上 Setup Node.js 22、`npm ci`、`npm run typecheck`、`npm test`、`npm run build`，验证 TypeScript 服务端。

它只验证“能编译/能测试/能部署”，不创建 Release，适合每次改代码后自动跑。

---

## 3. 怎么发一个新版本，标准操作步骤

以发布 `v1.0.1` 为例：

1. **修改版本号**：把 `fgs-client/CMakeLists.txt` 中的
   ```cmake
   project(FGS VERSION 1.0.1 LANGUAGES CXX)
   ```
   以及 `fgs-client/installer/windows/FGS.iss`、`fgs-client/scripts/package_macos.sh` 读取到的版本保持同步，脚本会自动从 CMakeLists 读取，Win 安装脚本需手动同步 `MyAppVersion`。
2. **提交代码**：
   ```bash
   git add -A
   git commit -m "release: v1.0.1"
   git push origin main
   ```
3. **打 tag 并推送**，核心一步：
   ```bash
   git tag -a v1.0.1 -m "FGS v1.0.1"
   git push origin v1.0.1
   ```
4. 打开 GitHub 仓库 → **Actions** → 看到 `Release` 正在运行，macos-build + windows-build → publish；
5. 等待完成后打开仓库 **Releases** 页面，会看到新版本 `v1.0.1`，下面挂着：
   - `FGS-1.0.1-macOS-arm64.dmg`
   - `FGS-1.0.1-win64-setup.exe`
   - `FGS-1.0.1-win64-portable.zip`
   - `SHA256SUMS.txt`
6. 如需修改说明：Releases 页面编辑 Release 正文即可，附件不需要重新构建。

### 3.1 只想重新跑构建 / 不发版本
- Actions → `Release` → `Run workflow`，选择 main 分支；
- 产物在本次 Workflow 运行页面的 **Artifacts** 区域下载，不会出现在 Releases 里。

### 3.2 删除/撤回某个 Release 或 tag
- 删 Release：Releases 页面 Edit → Delete；
- 删 tag，本地 + 远程：
  ```bash
  git tag -d v1.7.0
  git push origin :refs/tags/v1.7.0
  ```

---

## 4. 首次配置要点，GitHub 网页设置

1. **允许 Actions 创建 Release，写权限，**
   - 仓库 → Settings → Actions → General → Workflow permissions；
   - 选择 **Read and write permissions**，如果默认是 Read repository contents，Release 步骤会报 403。
2. **Actions 总开关**
   - Settings → Actions → General → Actions permissions：Allow all actions and reusable workflows，默认开启。
3. **手动 Release 上传权限**
   - 本项目使用 `secrets.GITHUB_TOKEN`，不需要配置额外 Secret；`softprops/action-gh-release` 会用它自动创建/更新 Release。
4. **Release 附件大小**
   - 单个附件 GitHub 免费账号上限约 2GB，本项目 DMG 约 27MB，CI 动态 Qt 会大一些，约 40~80MB，完全够用。

---

## 5. 常见问题排查

| 现象 | 原因 | 解决 |
|---|---|---|
| Actions 里 `Create GitHub Release` 报 403 Resource not accessible | 仓库 Workflow permissions 是只读 | Settings → Actions → General → Workflow permissions 改为 Read and write → 重新跑 workflow，或重推 tag |
| `package_macos.sh` 报“架构不是 arm64” | Qt/CMake 没指定 arm64 或 Runner 产出了 x86_64 | 确认使用 `CMakePresets.json` 中 `macos-*` 预设，已固定 `CMAKE_OSX_ARCHITECTURES=arm64`；本地静态 vcpkg 需 arm64-osx triplet |
| `install-qt-action` 下载失败/慢 | 网络或 Qt 镜像/版本问题 | 重跑，或配置缓存；必要时改用 `aqtinstall` 固定版本 |
| DMG 里 App 提示“已损坏/无法验证开发者” | 没有 Apple Developer ID，仅 ad-hoc 签名且未公证 | 这是当前发布策略的预期行为；按安装说明右键打开/系统设置放行；后续买证书用 `codesign + notarytool + stapler` 替代 ad-hoc |
| `macdeployqt` 没跑导致缺 Qt 库 | 脚本没识别到动态 Qt | 确认 Actions 里 `QT_ROOT_DIR` 已设置，且 `otool -L` 输出含 `@rpath/Qt`；脚本会自动检测 |
| Windows CI 失败 | 代码用了 macOS 专属分支或 Qt 版本差异 | 查看 Actions 日志；本地无法复现时先在 CI 日志定位具体编译行 |

---

## 6. Windows 安装包自动发布

`release.yml` 已包含 `windows-build` job：在 `windows-2022` 上安装 Qt 6.9.0 与 Inno Setup 6，在 `fgs-client/` 下构建 Release 后调用 `scripts/package_windows.ps1` 生成：

- `dist/FGS-1.7.0-win64-setup.exe`，Inno Setup 安装向导，安装包内附带 `vc_redist.x64.exe`
- `dist/FGS-1.7.0-win64-portable.zip`，免安装绿色包
- `dist/SHA256SUMS-windows.txt`，Windows 产物校验值

最终由 `publish` job 汇总 macOS + Windows 产物、生成统一的 `SHA256SUMS.txt` 并上传到同一个 GitHub Release，避免多个 job 并发写 Release 产生冲突。

---

## 7. 你每隔一段时间可以复习的检查清单

- [ ] 改代码 → push main 后，看 `CI` 两个 job 是否都绿；
- [ ] 发版前确认 `fgs-client/CMakeLists.txt` 版本号已改；
- [ ] `git tag -a vX.Y.Z -m "..."` 的 tag 一定以 `v` 开头，匹配 `v*`；
- [ ] `git push origin vX.Y.Z` 后检查 Actions 运行成功；
- [ ] Releases 页面确认 DMG + Windows setup/portable zip + SHA256SUMS 都挂上；
- [ ] 下载 DMG 在 Apple Silicon 上按安装说明实际装一遍；
- [ ] 维护 Release Notes，写清新增功能、已知问题、免签名放行方式。
