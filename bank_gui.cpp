/*
 * =====================================================
 * C++ 银行管理系统 — 可视化 GUI 版本（单文件，零依赖）
 * 功能：开户、查询、存款、取款、转账、修改密码、删除账户
 * 界面：Web 可视化界面（浏览器访问 http://localhost:8080）
 * 编译：g++ -std=c++17 bank_gui.cpp -o bank_gui
 * =====================================================
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <cstring>
#include <mutex>

#ifdef _WIN32
    #include <winsock2.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
    #include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#endif

using namespace std;
mutex bankMutex;

// ============================================================
// Account 类
// ============================================================
class Account {
private:
    string accountNumber, accountHolder, password;
    double balance;
    time_t creationDate;

public:
    Account() : balance(0), creationDate(time(nullptr)) {}
    Account(string num, string holder, string pwd, double bal)
        : accountNumber(num), accountHolder(holder), password(pwd),
          balance(bal), creationDate(time(nullptr)) {}

    string getAccountNumber() const { return accountNumber; }
    string getAccountHolder() const { return accountHolder; }
    double getBalance() const { return balance; }
    time_t getCreationDate() const { return creationDate; }
    bool validatePassword(string pwd) const { return password == pwd; }

    void deposit(double amount) { if (amount > 0) balance += amount; }
    bool withdraw(double amount) {
        if (amount > 0 && balance >= amount) { balance -= amount; return true; }
        return false;
    }
    bool transfer(Account &target, double amount) {
        if (withdraw(amount)) { target.deposit(amount); return true; }
        return false;
    }
    void changePassword(string oldPwd, string newPwd) {
        if (validatePassword(oldPwd)) password = newPwd;
    }

    string getCreationDateStr() const {
        char buf[64];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&creationDate));
        return string(buf);
    }

    string serialize() const {
        stringstream ss;
        ss << accountNumber << "|" << accountHolder << "|" << password << "|"
           << fixed << setprecision(2) << balance << "|" << creationDate;
        return ss.str();
    }

    static Account deserialize(const string &data) {
        stringstream ss(data);
        string token;
        vector<string> parts;
        while (getline(ss, token, '|')) parts.push_back(token);
        if (parts.size() == 5) {
            Account acc;
            acc.accountNumber = parts[0];
            acc.accountHolder = parts[1];
            acc.password = parts[2];
            acc.balance = stod(parts[3]);
            acc.creationDate = stol(parts[4]);
            return acc;
        }
        return Account();
    }
};

// ============================================================
// Bank 类
// ============================================================
class Bank {
private:
    vector<Account> accounts;
    string dataFilePath;

    Account* findAccount(const string &accountNumber) {
        for (auto &acc : accounts)
            if (acc.getAccountNumber() == accountNumber) return &acc;
        return nullptr;
    }

public:
    Bank(string path = "accounts.dat") : dataFilePath(path) {
        ifstream file(dataFilePath);
        if (file.is_open()) {
            string line;
            while (getline(file, line))
                if (!line.empty()) accounts.push_back(Account::deserialize(line));
            file.close();
        }
    }

    void saveToFile() {
        ofstream file(dataFilePath);
        for (const auto &acc : accounts)
            file << acc.serialize() << endl;
        file.close();
    }

    bool accountExists(const string &num) const {
        for (const auto &acc : accounts)
            if (acc.getAccountNumber() == num) return true;
        return false;
    }

    const vector<Account>& getAllAccounts() const { return accounts; }
    int getAccountCount() const { return (int)accounts.size(); }
    double getTotalBalance() const {
        double t = 0;
        for (const auto &a : accounts) t += a.getBalance();
        return t;
    }

    string openAccount(const string &num, const string &holder, const string &pwd) {
        if (accountExists(num)) return "账户号已存在";
        accounts.push_back(Account(num, holder, pwd, 0));
        saveToFile();
        return "开户成功";
    }

    Account* getAccount(const string &num) { return findAccount(num); }

    string queryAccount(const string &num, const string &pwd) {
        Account *acc = findAccount(num);
        if (!acc) return "账户不存在";
        if (!acc->validatePassword(pwd)) return "密码错误";
        return "验证成功";
    }

    string deposit(const string &num, const string &pwd, double amount) {
        Account *acc = findAccount(num);
        if (!acc) return "账户不存在";
        if (!acc->validatePassword(pwd)) return "密码错误";
        if (amount <= 0) return "金额无效";
        acc->deposit(amount);
        saveToFile();
        return "存款成功";
    }

    string withdraw(const string &num, const string &pwd, double amount) {
        Account *acc = findAccount(num);
        if (!acc) return "账户不存在";
        if (!acc->validatePassword(pwd)) return "密码错误";
        if (amount <= 0) return "金额无效";
        if (!acc->withdraw(amount)) return "余额不足";
        saveToFile();
        return "取款成功";
    }

    string transfer(const string &from, const string &pwd, const string &to, double amount) {
        if (from == to) return "不能给自己转账";
        Account *fromAcc = findAccount(from);
        Account *toAcc = findAccount(to);
        if (!fromAcc) return "转出账户不存在";
        if (!toAcc) return "转入账户不存在";
        if (!fromAcc->validatePassword(pwd)) return "密码错误";
        if (amount <= 0) return "金额无效";
        if (!fromAcc->transfer(*toAcc, amount)) return "余额不足";
        saveToFile();
        return "转账成功";
    }

    string changePassword(const string &num, const string &oldPwd, const string &newPwd) {
        Account *acc = findAccount(num);
        if (!acc) return "账户不存在";
        if (!acc->validatePassword(oldPwd)) return "原密码错误";
        acc->changePassword(oldPwd, newPwd);
        saveToFile();
        return "密码修改成功";
    }

    string deleteAccount(const string &num, const string &pwd) {
        Account *acc = findAccount(num);
        if (!acc) return "账户不存在";
        if (!acc->validatePassword(pwd)) return "密码错误";
        accounts.erase(
            remove_if(accounts.begin(), accounts.end(),
                      [&num](const Account &a) { return a.getAccountNumber() == num; }),
            accounts.end());
        saveToFile();
        return "删除成功";
    }
};

// ============================================================
// URL 解码
// ============================================================
string urlDecode(const string &src) {
    string result;
    for (size_t i = 0; i < src.length(); i++) {
        if (src[i] == '%' && i + 2 < src.length()) {
            int c;
            sscanf(src.substr(i + 1, 2).c_str(), "%x", &c);
            result += (char)c;
            i += 2;
        } else if (src[i] == '+') {
            result += ' ';
        } else {
            result += src[i];
        }
    }
    return result;
}

// ============================================================
// JSON 转义
// ============================================================
string jsonEscape(const string &s) {
    string r;
    for (char c : s) {
        if (c == '"') r += "\\\"";
        else if (c == '\\') r += "\\\\";
        else if (c == '\n') r += "\\n";
        else r += c;
    }
    return r;
}

// ============================================================
// HTML 页面（内嵌，完全自包含）
// ============================================================
const string HTML_PAGE = R"HTML(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>🏦 银行管理系统 v2.0</title>
<style>
* { margin: 0; padding: 0; box-sizing: border-box; }
body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif; background: #f0f2f5; min-height: 100vh; }
.header { background: linear-gradient(135deg, #1a237e, #283593); color: white; padding: 20px 40px; display: flex; justify-content: space-between; align-items: center; box-shadow: 0 2px 10px rgba(0,0,0,0.2); }
.header h1 { font-size: 24px; }
.header .time { font-size: 14px; opacity: 0.9; }
.container { max-width: 1200px; margin: 0 auto; padding: 20px; }
.stats { display: grid; grid-template-columns: repeat(3, 1fr); gap: 16px; margin-bottom: 20px; }
.stat-card { background: white; border-radius: 12px; padding: 20px; box-shadow: 0 2px 8px rgba(0,0,0,0.06); text-align: center; }
.stat-card .label { font-size: 14px; color: #888; margin-bottom: 8px; }
.stat-card .value { font-size: 32px; font-weight: bold; }
.stat-card.blue .value { color: #1976D2; }
.stat-card.green .value { color: #388E3C; }
.stat-card.orange .value { color: #F57C00; font-size: 18px; }
.actions { display: grid; grid-template-columns: repeat(7, 1fr); gap: 10px; margin-bottom: 20px; }
.btn { padding: 16px 8px; border: none; border-radius: 10px; color: white; font-size: 14px; font-weight: bold; cursor: pointer; transition: all 0.2s; text-align: center; }
.btn:hover { transform: translateY(-2px); box-shadow: 0 4px 12px rgba(0,0,0,0.2); }
.btn:active { transform: translateY(0); }
.btn-open { background: #4CAF50; }
.btn-query { background: #2196F3; }
.btn-deposit { background: #FF9800; }
.btn-withdraw { background: #9C27B0; }
.btn-transfer { background: #00BCD4; }
.btn-chpwd { background: #795548; }
.btn-delete { background: #f44336; }
.panel { background: white; border-radius: 12px; padding: 24px; box-shadow: 0 2px 8px rgba(0,0,0,0.06); margin-bottom: 20px; }
.panel h3 { margin-bottom: 16px; color: #333; border-bottom: 2px solid #e0e0e0; padding-bottom: 10px; }
table { width: 100%; border-collapse: collapse; }
th { background: #f5f5f5; padding: 12px; text-align: center; font-weight: bold; color: #555; border-bottom: 2px solid #ddd; }
td { padding: 10px 12px; text-align: center; border-bottom: 1px solid #eee; }
tr:hover td { background: #f8f9ff; }
tr:nth-child(even) td { background: #fafafa; }
tr:nth-child(even):hover td { background: #f0f2ff; }
.badge { padding: 4px 12px; border-radius: 20px; font-size: 12px; font-weight: bold; }
.badge-active { background: #E8F5E9; color: #388E3C; }
.modal-overlay { display: none; position: fixed; top: 0; left: 0; right: 0; bottom: 0; background: rgba(0,0,0,0.5); z-index: 1000; justify-content: center; align-items: center; }
.modal-overlay.active { display: flex; }
.modal { background: white; border-radius: 16px; padding: 30px; width: 450px; max-width: 90vw; max-height: 90vh; overflow-y: auto; box-shadow: 0 20px 60px rgba(0,0,0,0.3); animation: slideIn 0.3s ease; }
@keyframes slideIn { from { transform: translateY(-30px); opacity: 0; } to { transform: translateY(0); opacity: 1; } }
.modal h2 { margin-bottom: 20px; color: #333; position: sticky; top: 0; background: white; padding-bottom: 10px; z-index: 1; }
.form-group { margin-bottom: 16px; }
.form-group label { display: block; margin-bottom: 6px; color: #555; font-weight: 500; font-size: 14px; }
.form-group input { width: 100%; padding: 10px 14px; border: 1px solid #ddd; border-radius: 8px; font-size: 14px; transition: border 0.2s; }
.form-group input:focus { outline: none; border-color: #2196F3; box-shadow: 0 0 0 3px rgba(33,150,243,0.1); }
.form-group input[type="password"] { letter-spacing: 3px; }
.modal-buttons { display: flex; gap: 10px; justify-content: flex-end; margin-top: 20px; position: sticky; bottom: 0; background: white; padding-top: 10px; z-index: 1; }
.modal-buttons button { padding: 12px 28px; border: none; border-radius: 8px; font-size: 15px; font-weight: bold; cursor: pointer; min-width: 100px; }
.btn-submit { background: #2196F3; color: white; }
.btn-submit:hover { background: #1976D2; }
.btn-cancel { background: #eee; color: #555; }
.btn-cancel:hover { background: #ddd; }
.btn-danger { background: #f44336 !important; color: white !important; }
.btn-danger:hover { background: #d32f2f !important; }
.toast { position: fixed; top: 20px; right: 20px; padding: 14px 24px; border-radius: 10px; color: white; font-weight: bold; z-index: 2000; animation: fadeIn 0.3s ease; box-shadow: 0 4px 12px rgba(0,0,0,0.2); }
@keyframes fadeIn { from { opacity: 0; transform: translateX(40px); } to { opacity: 1; transform: translateX(0); } }
.toast-success { background: #4CAF50; }
.toast-error { background: #f44336; }
.result-box { background: #f5f5f5; border-radius: 8px; padding: 16px; margin-top: 16px; font-family: monospace; font-size: 14px; line-height: 1.8; white-space: pre-wrap; display: none; }
.result-box.show { display: block; }
.warn-text { color: #f44336; font-size: 13px; margin-bottom: 10px; text-align: center; }
</style>
</head>
<body>
<div class="header">
    <h1>🏦 银行管理系统 v2.0（可视化版）</h1>
    <span class="time" id="clock"></span>
</div>
<div class="container">
    <div class="stats">
        <div class="stat-card blue"><div class="label">📊 总账户数</div><div class="value" id="totalAccounts">0</div></div>
        <div class="stat-card green"><div class="label">💰 总余额</div><div class="value" id="totalBalance">¥0.00</div></div>
        <div class="stat-card orange"><div class="label">🕐 最后刷新</div><div class="value" id="lastRefresh">--</div></div>
    </div>
    <div class="panel">
        <h3>🎯 快捷操作</h3>
        <div class="actions">
            <button class="btn btn-open" onclick="showModal('open')">📝<br>开户</button>
            <button class="btn btn-query" onclick="showModal('query')">🔍<br>查询</button>
            <button class="btn btn-deposit" onclick="showModal('deposit')">💰<br>存款</button>
            <button class="btn btn-withdraw" onclick="showModal('withdraw')">💸<br>取款</button>
            <button class="btn btn-transfer" onclick="showModal('transfer')">📤<br>转账</button>
            <button class="btn btn-chpwd" onclick="showModal('chpwd')">🔑<br>改密</button>
            <button class="btn btn-delete" onclick="showModal('delete')">🗑️<br>删除</button>
        </div>
    </div>
    <div class="panel">
        <h3>📋 账户列表 <button onclick="refreshData()" style="float:right;padding:6px 16px;border:none;background:#607D8B;color:white;border-radius:6px;cursor:pointer;">🔄 刷新</button></h3>
        <table><thead><tr><th>账户号</th><th>持有人</th><th>余额</th><th>开户时间</th><th>状态</th></tr></thead>
        <tbody id="accountTableBody"><tr><td colspan="5" style="color:#999;">暂无账户数据</td></tr></tbody></table>
    </div>
</div>

<!-- 对话框 -->
<div class="modal-overlay" id="modalOverlay">
    <div class="modal" id="modal">
        <h2 id="modalTitle">操作</h2>
        <div id="modalContent"></div>
        <div class="result-box" id="resultBox"></div>
        <div class="modal-buttons">
            <button class="btn-cancel" onclick="closeModal()">取消</button>
            <button type="button" class="btn-submit" id="btnSubmit" onclick="submitForm()">✅ 确认</button>
        </div>
    </div>
</div>
<div id="toast" class="toast" style="display:none;"></div>

<script>
let currentAction = '';

function updateClock() {
    const now = new Date();
    document.getElementById('clock').textContent = now.toLocaleString('zh-CN');
}
setInterval(updateClock, 1000);
updateClock();

function showToast(msg, type) {
    const t = document.getElementById('toast');
    t.textContent = msg;
    t.className = 'toast toast-' + (type === 'success' ? 'success' : 'error');
    t.style.display = 'block';
    setTimeout(() => t.style.display = 'none', 3500);
}

function showModal(action) {
    currentAction = action;
    const overlay = document.getElementById('modalOverlay');
    const resultBox = document.getElementById('resultBox');
    const modalContent = document.getElementById('modalContent');
    const btnSubmit = document.getElementById('btnSubmit');

    overlay.classList.add('active');
    resultBox.classList.remove('show');
    resultBox.textContent = '';

    const titles = { open: '📝 开户', query: '🔍 查询账户', deposit: '💰 存款', withdraw: '💸 取款', transfer: '📤 转账', chpwd: '🔑 修改密码', delete: '🗑️ 删除账户' };
    document.getElementById('modalTitle').textContent = titles[action] || '操作';

    let html = '';
    if (action === 'open') {
        html = `<div class="form-group"><label>账户号</label><input id="f1" placeholder="数字和字母组成" autocomplete="off"></div>
                <div class="form-group"><label>持有人姓名</label><input id="f2" placeholder="请输入姓名" autocomplete="off"></div>
                <div class="form-group"><label>密码（至少6位）</label><input id="f3" type="password" placeholder="至少6位" autocomplete="off"></div>
                <div class="form-group"><label>确认密码</label><input id="f4" type="password" placeholder="再次输入密码" autocomplete="off"></div>`;
    } else if (action === 'delete') {
        html = `<p class="warn-text">⚠️ 此操作不可撤销！账户所有数据将被永久删除。</p>
                <div class="form-group"><label>账户号</label><input id="f1" placeholder="请输入账户号" autocomplete="off"></div>
                <div class="form-group"><label>密码</label><input id="f2" type="password" placeholder="请输入密码" autocomplete="off"></div>
                <div class="form-group"><label>输入 DELETE 确认</label><input id="f3" placeholder="请输入 DELETE" autocomplete="off"></div>`;
    } else if (action === 'query') {
        html = `<div class="form-group"><label>账户号</label><input id="f1" placeholder="请输入账户号" autocomplete="off"></div>
                <div class="form-group"><label>密码</label><input id="f2" type="password" placeholder="请输入密码" autocomplete="off"></div>`;
    } else if (action === 'deposit' || action === 'withdraw') {
        html = `<div class="form-group"><label>账户号</label><input id="f1" placeholder="请输入账户号" autocomplete="off"></div>
                <div class="form-group"><label>密码</label><input id="f2" type="password" placeholder="请输入密码" autocomplete="off"></div>
                <div class="form-group"><label>${action==='deposit'?'存款':'取款'}金额 (元)</label><input id="f3" type="number" step="0.01" min="0.01" placeholder="请输入金额" autocomplete="off"></div>`;
    } else if (action === 'transfer') {
        html = `<div class="form-group"><label>转出账户号</label><input id="f1" placeholder="请输入您的账户号" autocomplete="off"></div>
                <div class="form-group"><label>密码</label><input id="f2" type="password" placeholder="请输入密码" autocomplete="off"></div>
                <div class="form-group"><label>转入账户号</label><input id="f3" placeholder="请输入对方账户号" autocomplete="off"></div>
                <div class="form-group"><label>转账金额 (元)</label><input id="f4" type="number" step="0.01" min="0.01" placeholder="请输入金额" autocomplete="off"></div>`;
    } else if (action === 'chpwd') {
        html = `<div class="form-group"><label>账户号</label><input id="f1" placeholder="请输入账户号" autocomplete="off"></div>
                <div class="form-group"><label>原密码</label><input id="f2" type="password" placeholder="请输入原密码" autocomplete="off"></div>
                <div class="form-group"><label>新密码（至少6位）</label><input id="f3" type="password" placeholder="至少6位" autocomplete="off"></div>
                <div class="form-group"><label>确认新密码</label><input id="f4" type="password" placeholder="再次输入新密码" autocomplete="off"></div>`;
    }
    modalContent.innerHTML = html;
    btnSubmit.className = action === 'delete' ? 'btn-danger' : 'btn-submit';
    btnSubmit.textContent = action === 'delete' ? '🗑️ 确认删除' : '✅ 确认';
    btnSubmit.disabled = false;
    btnSubmit.style.opacity = '1';
    btnSubmit.style.pointerEvents = 'auto';

    // 自动聚焦第一个输入框
    setTimeout(() => {
        const firstInput = document.getElementById('f1');
        if (firstInput) firstInput.focus();
    }, 100);
}

function closeModal() {
    document.getElementById('modalOverlay').classList.remove('active');
    currentAction = '';
}

// 支持 Enter 键提交
document.addEventListener('keydown', function(e) {
    if (e.key === 'Enter' && document.getElementById('modalOverlay').classList.contains('active')) {
        e.preventDefault();
        submitForm();
    }
    if (e.key === 'Escape') {
        closeModal();
    }
});

async function submitForm() {
    try {
    const action = currentAction;
    if (!action) { showToast('请先选择操作', 'error'); return; }

    const getVal = id => {
        const el = document.getElementById(id);
        return el ? (el.value || '').trim() : '';
    };

    let params = [];
    if (action === 'open') {
        const n=getVal('f1'), h=getVal('f2'), p=getVal('f3'), p2=getVal('f4');
        if(!n||!h||!p){showToast('所有字段不能为空','error');return;}
        if(p.length<6){showToast('密码至少6位','error');return;}
        if(p!==p2){showToast('两次密码不一致','error');return;}
        params=[`action=open`,`num=${encodeURIComponent(n)}`,`holder=${encodeURIComponent(h)}`,`pwd=${encodeURIComponent(p)}`];
    } else if (action === 'query') {
        params=[`action=query`,`num=${encodeURIComponent(getVal('f1'))}`,`pwd=${encodeURIComponent(getVal('f2'))}`];
    } else if (action === 'deposit' || action === 'withdraw') {
        params=[`action=${action}`,`num=${encodeURIComponent(getVal('f1'))}`,`pwd=${encodeURIComponent(getVal('f2'))}`,`amount=${getVal('f3')}`];
    } else if (action === 'transfer') {
        params=[`action=transfer`,`from=${encodeURIComponent(getVal('f1'))}`,`pwd=${encodeURIComponent(getVal('f2'))}`,`to=${encodeURIComponent(getVal('f3'))}`,`amount=${getVal('f4')}`];
    } else if (action === 'chpwd') {
        const np=getVal('f3'), np2=getVal('f4');
        if(np.length<6){showToast('新密码至少6位','error');return;}
        if(np!==np2){showToast('新密码两次不一致','error');return;}
        params=[`action=chpwd`,`num=${encodeURIComponent(getVal('f1'))}`,`old=${encodeURIComponent(getVal('f2'))}`,`new=${encodeURIComponent(np)}`];
    } else if (action === 'delete') {
        if(getVal('f3')!=='DELETE'){showToast('请输入 DELETE 确认','error');return;}
        params=[`action=delete`,`num=${encodeURIComponent(getVal('f1'))}`,`pwd=${encodeURIComponent(getVal('f2'))}`];
    }

    if (params.length === 0) { showToast('参数错误', 'error'); return; }

        const resp = await fetch('/api?' + params.join('&'));
        const data = await resp.json();
        if (data.success) {
            if (data.info) {
                const box = document.getElementById('resultBox');
                if (box) {
                    box.textContent = JSON.stringify(data.info, null, 2);
                    box.classList.add('show');
                }
            }
            showToast(data.message, 'success');
            if (action === 'open' || action === 'deposit' || action === 'withdraw' || action === 'transfer' || action === 'delete') {
                refreshData();
            }
        } else {
            showToast(data.message, 'error');
        }
    } catch(e) {
        showToast('操作失败：' + (e.message || '未知错误'), 'error');
    }
}

async function refreshData() {
    try {
        const resp = await fetch('/api?action=list');
        const data = await resp.json();
        document.getElementById('totalAccounts').textContent = data.totalAccounts;
        document.getElementById('totalBalance').textContent = '¥' + parseFloat(data.totalBalance).toFixed(2);
        document.getElementById('lastRefresh').textContent = new Date().toLocaleTimeString('zh-CN');

        let tbody = document.getElementById('accountTableBody');
        if (data.accounts && data.accounts.length > 0) {
            tbody.innerHTML = data.accounts.map(a =>
                `<tr><td>${a.num}</td><td>${a.holder}</td><td style="text-align:right;font-weight:bold;color:#388E3C;">¥${parseFloat(a.balance).toFixed(2)}</td><td>${a.date}</td><td><span class="badge badge-active">✅ 正常</span></td></tr>`
            ).join('');
        } else {
            tbody.innerHTML = '<tr><td colspan="5" style="color:#999;padding:30px;">📭 暂无账户数据，请先开户</td></tr>';
        }
    } catch(e) {
        console.error(e);
    }
}

document.getElementById('modalOverlay').addEventListener('click', function(e) {
    if (e.target === this) closeModal();
});

setInterval(refreshData, 10000);
refreshData();
</script>
</body>
</html>
)HTML";

// ============================================================
// HTTP 服务器
// ============================================================
Bank bank("accounts.dat");

string buildAccountListJson() {
    string json = R"({"accounts":[)";
    const auto &all = bank.getAllAccounts();
    for (size_t i = 0; i < all.size(); i++) {
        if (i > 0) json += ",";
        json += R"({"num":")" + jsonEscape(all[i].getAccountNumber()) + R"(","holder":")"
              + jsonEscape(all[i].getAccountHolder()) + R"(","balance":")"
              + to_string(all[i].getBalance()) + R"(","date":")"
              + all[i].getCreationDateStr() + R"("})";
    }
    json += R"(],"totalAccounts":)" + to_string(bank.getAccountCount())
         + R"(,"totalBalance":")" + to_string(bank.getTotalBalance()) + R"("})";
    return json;
}

string buildInfoJson(const Account &acc) {
    return R"({"accountNumber":")" + jsonEscape(acc.getAccountNumber())
         + R"(","accountHolder":")" + jsonEscape(acc.getAccountHolder())
         + R"(","balance":)" + to_string(acc.getBalance())
         + R"(,"creationDate":")" + acc.getCreationDateStr() + R"("})";
}

string handleApiRequest(const string &query) {    // 解析参数
    string action, num, holder, pwd, oldPwd, newPwd, from, to;
    double amount = 0;

    size_t pos = 0;
    while (pos < query.length()) {
        size_t eq = query.find('=', pos);
        size_t amp = query.find('&', pos);
        if (amp == string::npos) amp = query.length();
        if (eq != string::npos && eq < amp) {
            string key = query.substr(pos, eq - pos);
            string val = urlDecode(query.substr(eq + 1, amp - eq - 1));
            if (key == "action") action = val;
            else if (key == "num") num = val;
            else if (key == "holder") holder = val;
            else if (key == "pwd") pwd = val;
            else if (key == "old") oldPwd = val;
            else if (key == "new") newPwd = val;
            else if (key == "from") from = val;
            else if (key == "to") to = val;
            else if (key == "amount") amount = stod(val);
        }
        pos = amp + 1;
    }

    lock_guard<mutex> guard(bankMutex);

    if (action == "list") {
        return buildAccountListJson();
    }

    string result;
    bool success = false;

    if (action == "open") {
        result = bank.openAccount(num, holder, pwd);
        success = (result == "开户成功");
    } else if (action == "query") {
        result = bank.queryAccount(num, pwd);
        success = (result == "验证成功");
        if (success) {
            Account *acc = bank.getAccount(num);
            if (acc) {
                return R"({"success":true,"message":"验证成功","info":)"
                     + buildInfoJson(*acc) + "}";
            }
        }
    } else if (action == "deposit") {
        result = bank.deposit(num, pwd, amount);
        success = (result == "存款成功");
        if (success) {
            Account *acc = bank.getAccount(num);
            string info = acc ? buildInfoJson(*acc) : "{}";
            return R"({"success":true,"message":"存款成功","info":)" + info + "}";
        }
    } else if (action == "withdraw") {
        result = bank.withdraw(num, pwd, amount);
        success = (result == "取款成功");
        if (success) {
            Account *acc = bank.getAccount(num);
            string info = acc ? buildInfoJson(*acc) : "{}";
            return R"({"success":true,"message":"取款成功","info":)" + info + "}";
        }
    } else if (action == "transfer") {
        result = bank.transfer(from, pwd, to, amount);
        success = (result == "转账成功");
        if (success) {
            Account *acc = bank.getAccount(from);
            string info = acc ? buildInfoJson(*acc) : "{}";
            return R"({"success":true,"message":"转账成功","info":)" + info + "}";
        }
    } else if (action == "chpwd") {
        result = bank.changePassword(num, oldPwd, newPwd);
        success = (result == "密码修改成功");
    } else if (action == "delete") {
        result = bank.deleteAccount(num, pwd);
        success = (result == "删除成功");
    }

    return R"({"success":)" + string(success ? "true" : "false")
         + R"(,"message":")" + jsonEscape(result) + R"("})";
}

string buildHttpResponse(const string &body, const string &contentType = "application/json") {
    return "HTTP/1.1 200 OK\r\nContent-Type: " + contentType
         + "; charset=utf-8\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: "
         + to_string(body.length()) + "\r\nConnection: close\r\n\r\n" + body;
}

void handleClient(int clientSocket) {
    char buffer[4096];
    int bytesRead = (int)recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

    if (bytesRead > 0) {
        buffer[bytesRead] = '\0';
        string request(buffer);

        string response;
        if (request.find("GET /api?") != string::npos) {
            size_t qStart = request.find("GET /api?") + 9;
            size_t qEnd = request.find(" HTTP/");
            if (qEnd == string::npos) qEnd = request.length();
            string query = request.substr(qStart, qEnd - qStart);
            response = buildHttpResponse(handleApiRequest(query));
        } else if (request.find("GET / ") != string::npos || request.find("GET / HTTP") != string::npos) {
            response = buildHttpResponse(HTML_PAGE, "text/html");
        } else if (request.find("GET /favicon") != string::npos) {
            response = "HTTP/1.1 204 No Content\r\n\r\n";
        } else {
            response = buildHttpResponse(HTML_PAGE, "text/html");
        }

        send(clientSocket, response.c_str(), response.length(), 0);
    }

#ifndef _WIN32
    shutdown(clientSocket, SHUT_WR);
#endif
#ifdef _WIN32
    closesocket(clientSocket);
#else
    close(clientSocket);
#endif
}
// ============================================================
// 主函数
// ============================================================
int main() {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif

    int serverSocket = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) {
        cerr << "❌ 无法创建 socket！" << endl;
        return 1;
    }

    // 允许端口复用
    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(8080);

    if (::bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        cerr << "❌ 端口 8080 绑定失败！请检查端口是否被占用。" << endl;
        return 1;
    }

    if (listen(serverSocket, 10) < 0) {
        cerr << "❌ 监听失败！" << endl;
        return 1;
    }

    cout << endl;
    // 获取本机 IP 地址
    string localIP = "127.0.0.1";
#ifndef _WIN32
    struct ifaddrs *ifaddr;
    if (getifaddrs(&ifaddr) == 0) {
        for (struct ifaddrs *ifa = ifaddr; ifa; ifa = ifa->ifa_next) {
            if (ifa->ifa_addr && ifa->ifa_addr->sa_family == AF_INET) {
                void *addr = &((struct sockaddr_in*)ifa->ifa_addr)->sin_addr;
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, addr, ip, sizeof(ip));
                string ipStr(ip);
                // 排除回环地址，优先取 en0/en1（Wi-Fi/以太网）
                if (ipStr != "127.0.0.1") {
                    string name(ifa->ifa_name);
                    if (name == "en0" || name == "en1") { localIP = ipStr; break; }
                    if (localIP == "127.0.0.1") localIP = ipStr;
                }
            }
        }
        freeifaddrs(ifaddr);
    }
#endif

    cout << "╔══════════════════════════════════════════════════════╗" << endl;
    cout << "║        🏦  银行管理系统 v2.0（可视化版）            ║" << endl;
    cout << "╠══════════════════════════════════════════════════════╣" << endl;
    cout << "║                                                      ║" << endl;
    cout << "║   ✅ 服务器已启动！                                  ║" << endl;
    cout << "║                                                      ║" << endl;
    cout << "║   🌐 本机访问：                                      ║" << endl;
    cout << "║      http://127.0.0.1:8080                          ║" << endl;
    cout << "║                                                      ║" << endl;
    cout << "║   📱 其他设备访问：                                  ║" << endl;
    cout << "║      http://" << localIP << ":8080";
    for (int pad = (int)localIP.length(); pad < 28; pad++) cout << " ";
    cout << "║" << endl;
    cout << "║                                                      ║" << endl;
    cout << "║   💡 提示：                                          ║" << endl;
    cout << "║      • 所有操作均支持鼠标点击                        ║" << endl;
    cout << "║      • 数据自动保存到 accounts.dat                   ║" << endl;
    cout << "║      • 按 Ctrl+C 退出服务器                          ║" << endl;
    cout << "║                                                      ║" << endl;
    cout << "╚══════════════════════════════════════════════════════╝" << endl;
    cout << endl;

    // 自动弹出浏览器（fork 子进程，不阻塞服务器）
#ifndef _WIN32
    if (fork() == 0) {
        unsetenv("ALL_PROXY"); unsetenv("HTTP_PROXY"); unsetenv("HTTPS_PROXY");
        unsetenv("all_proxy"); unsetenv("http_proxy"); unsetenv("https_proxy");
        execlp("open", "open", "http://127.0.0.1:8080", (char*)nullptr);
        _exit(0);
    }
#endif

    // 处理客户端请求
    while (true) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);        int clientSocket = (int)accept(serverSocket, (sockaddr*)&clientAddr, &clientLen);
        if (clientSocket >= 0) {
            handleClient(clientSocket);
        }
    }

#ifdef _WIN32
    closesocket(serverSocket);
    WSACleanup();
#else
    close(serverSocket);
#endif

    return 0;
}
