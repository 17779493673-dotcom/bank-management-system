#!/bin/bash
cd "$(dirname "$0")"

echo "══════════════════════════════════════════════════════"
echo "  🏦  银行管理系统 v2.0（公网版）"
echo "══════════════════════════════════════════════════════"
echo ""

# 编译
g++ -std=c++17 bank_gui.cpp -o bank_gui 2>/dev/null

# 启动服务器（静默）
./bank_gui > /dev/null 2>&1 &
SERVER_PID=$!
sleep 1

# 创建公网隧道
echo "🌍 正在创建公网隧道（约5-10秒）..."
ssh -o StrictHostKeyChecking=no -o ServerAliveInterval=30 \
    -R 80:localhost:8080 nokey@localhost.run 2>&1 | \
while IFS= read -r line; do
    # 提取 lhr.life URL
    if [[ "$line" =~ (https?://[a-z0-9]+\.lhr\.life) ]]; then
        URL="${BASH_REMATCH[1]}"
        echo ""
        echo "══════════════════════════════════════════════════════"
        echo ""
        echo "  ✅  公网链接（任何地方、任何设备都能打开）："
        echo ""
        echo "      $URL"
        echo ""
        echo "  复制这个链接发给任何人即可使用！"
        echo "  不需要同一 WiFi，全球都能访问"
        echo ""
        echo "  🛑  按 Ctrl+C 退出"
        echo ""
        echo "══════════════════════════════════════════════════════"
    fi
done

kill $SERVER_PID 2>/dev/null
