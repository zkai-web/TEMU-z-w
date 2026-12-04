#!/usr/bin/env bash
# ============================================================
# LoongArch32_Lite_FullSyS —— 首次入库脚本
# 用法：在 Git Bash 里执行  bash git-setup.sh
# ============================================================
set -uo pipefail
cd "$(dirname "$0")" || exit 1

REMOTE="https://github.com/zkai-web/TEMU-z-w.git"
OWNER="zkai-web"
MAIL="zkai55182@gmail.com"
TAG="v0.0-import"

step() { printf '\n\033[36m===== %s =====\033[0m\n' "$1"; }
ok()   { printf '\033[32m  [OK] %s\033[0m\n' "$1"; }
warn() { printf '\033[33m  [注意] %s\033[0m\n' "$1"; }
die()  { printf '\033[31m  [失败] %s\033[0m\n' "$1"; exit 1; }

# ---------- 0. 位置检查 ----------
step "0/7 检查当前位置"
pwd
if [ ! -d CPU ] || [ ! -d TEMU ]; then
  die "当前目录下找不到 CPU/ 或 TEMU/，不是框架根目录，脚本终止"
fi
ok "目录正确（含 CPU/ 与 TEMU/）"

# ---------- 1. Git 身份 ----------
step "1/7 配置提交身份"
git config --global user.name  "$OWNER"
git config --global user.email "$MAIL"
printf '  user.name  = %s\n  user.email = %s\n' \
  "$(git config --global user.name)" "$(git config --global user.email)"

# ---------- 2. 初始化 ----------
step "2/7 初始化仓库"
if [ -d .git ]; then
  warn "已存在 .git，跳过 init"
else
  git init -b main || die "git init 失败"
  ok "已初始化，分支 main"
fi

# ---------- 3. 关联远程 ----------
step "3/7 关联远程仓库"
if git remote get-url origin >/dev/null 2>&1; then
  git remote set-url origin "$REMOTE"
  warn "origin 已存在，已重设为 $REMOTE"
else
  git remote add origin "$REMOTE" || die "添加 origin 失败"
  ok "已添加 origin"
fi
git remote -v

# ---------- 4. 取回远端 LICENSE ----------
step "4/7 取回远端 LICENSE（可选，失败不中断）"
if git fetch origin main 2>/dev/null; then
  if git checkout origin/main -- LICENSE 2>/dev/null; then
    ok "LICENSE 已保留"
  else
    warn "远端无 LICENSE，跳过"
  fi
else
  warn "fetch 失败（网络或仓库为空），跳过"
fi

# ---------- 5. 暂存并检查 ----------
step "5/7 暂存文件并检查"
git add -A
COUNT=$(git diff --cached --name-only | wc -l | tr -d ' ')
printf '  暂存文件数: %s\n\n' "$COUNT"

echo "  顶层条目："
git diff --cached --name-only | awk -F/ '{print $1}' | sort -u | sed 's/^/    /'
echo ""

BAD=$(git diff --cached --name-only | grep -Ei '\.(bin|coe|jou|log)$|/build/' | head -20 || true)
if [ -n "$BAD" ]; then
  warn "发现疑似构建产物："
  printf '%s\n' "$BAD" | sed 's/^/    /'
  die "请先清理这些文件，或在 .gitignore 中排除后再运行本脚本"
fi
ok "未发现 *.bin / *.coe / build/ 等构建产物"

if git diff --cached --quiet; then
  warn "没有任何待提交改动（可能之前已提交过）"
  SKIP_COMMIT=1
else
  SKIP_COMMIT=0
  printf '\n  确认无误按回车继续提交；有问题按 Ctrl+C 退出。'
  read -r _
fi

# ---------- 6. 提交并推送 ----------
step "6/7 提交并推送到 GitHub"
if [ "$SKIP_COMMIT" -eq 0 ]; then
  git commit -m "chore: 导入 LoongArch32_Lite 框架，建立开发计划与日志规范" \
    || die "提交失败（检查上面报错，常见原因是 user.email 未配置）"
  ok "提交完成"
fi

git branch -M main
echo "  即将执行 force 推送（远端只有建仓时的 Initial commit，会被覆盖）"
git push -u origin main --force || die "推送失败。若是认证问题，注意 GitHub 需 Personal Access Token 而非账号密码"
ok "已推送 main"

# ---------- 7. 打 tag ----------
step "7/7 打 tag 并推送"
if git rev-parse "$TAG" >/dev/null 2>&1; then
  warn "tag $TAG 已存在，跳过创建"
else
  git tag -a "$TAG" \
    -m "项目启动：框架导入 + 开发计划 + 开发日志，尚未编写任何指令代码" \
    -m "1) 导入 LoongArch32_Lite_FullSyS 官方框架（CPU / SOC / TEMU），指令集确认为 LoongArch32（Level 2），LA32R + 软浮点" \
    -m "2) 新增 docs/开发计划.md：4 人按文件所有权分工，3 个 Sprint / 15 个工作日逐日计划" \
    -m "3) 新增 docs/devlog.md：提交与 tag 规范、D0 启动记录" \
    -m "4) 新增 .gitignore：排除 TEMU 构建产物与 Vivado 运行时生成物" \
    || die "创建 tag 失败"
  ok "tag $TAG 已创建"
fi

git push origin --tags || die "推送 tag 失败"

echo ""
echo "  远端 tag 列表："
git ls-remote --tags origin | sed 's/^/    /'

step "全部完成"
echo "  仓库：https://github.com/zkai-web/TEMU-z-w"
echo "  下一步：安装 loongarch32r 交叉工具链，验证 make 通过后打 v0.1-env"
