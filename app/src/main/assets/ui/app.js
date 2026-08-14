let targetPid = null;
let searchType = 'int';
let searchValue = '';
let pendingCallback = null;

function exec(cmd) {
    return new Promise((resolve) => {
        pendingCallback = resolve;
        window.Android.exec(cmd);
    });
}

// Android 桥接回调
window.onResult = function(result) {
    if (pendingCallback) {
        pendingCallback(result);
        pendingCallback = null;
    }
};

function showTab(name, btn) {
    document.querySelectorAll('.tab-content').forEach(el => el.classList.remove('active'));
    document.querySelectorAll('.tab').forEach(el => el.classList.remove('active'));
    document.getElementById('tab-' + name).classList.add('active');
    btn.classList.add('active');
}

async function refreshProcesses() {
    const list = document.getElementById('process-list');
    list.innerHTML = '<div class="item"><span class="name">加载中...</span></div>';
    
    const result = await exec('list');
    const lines = result.split(/\\n|\n/).filter(l => l.trim());
    
    list.innerHTML = '';
    let found = 0;
    lines.forEach(line => {
        if (line.startsWith('OK')) return;
        const parts = line.trim().split(/\s+/);
        if (parts.length >= 2) {
            found++;
            const pid = parts[0];
            const name = parts.slice(1).join(' ');
            const item = document.createElement('div');
            item.className = 'item';
            item.innerHTML = `
                <span class="name">${name}<br><small style="color:#8b949e">PID: ${pid}</small></span>
                <button onclick="selectTarget(${pid}, '${name.replace(/'/g, "\\'")}')">选择</button>
            `;
            list.appendChild(item);
        }
    });
    
    if (found === 0) {
        list.innerHTML = '<div class="item"><span class="name">无进程</span></div>';
    }
}

async function selectTarget(pid, name) {
    targetPid = pid;
    await exec(`target ${pid}`);
    document.getElementById('target-info').textContent = `目标: ${name} (PID: ${pid})`;
    showTab('search', document.querySelectorAll('.tab')[1]);
}

async function doSearch() {
    searchValue = document.getElementById('search-value').value;
    searchType = document.getElementById('search-type').value;
    
    if (!searchValue) return;
    
    const info = document.getElementById('search-info');
    info.textContent = `搜索 ${searchValue} (${searchType})...`;
    
    const result = await exec(`search ${searchValue} ${searchType}`);
    const lines = result.split(/\\n|\n/).filter(l => l.trim());
    
    const div = document.getElementById('search-results');
    div.innerHTML = '';
    
    let found = 0;
    lines.forEach(line => {
        if (line.startsWith('OK') || line.startsWith('ERROR')) {
            info.textContent = line;
            return;
        }
        const addr = line.trim();
        if (addr && /^[0-9a-f]+$/.test(addr)) {
            found++;
            const item = document.createElement('div');
            item.className = 'item';
            item.innerHTML = `
                <span class="name">0x${addr}</span>
                <button onclick="modifyAddr('${addr}')">修改</button>
                <button class="warn" onclick="lockAddr('${addr}')">锁定</button>
            `;
            div.appendChild(item);
        }
    });
    
    if (found === 0 && lines.length > 0) {
        div.innerHTML = '<div class="item"><span class="name">请用筛选缩小范围</span></div>';
    }
    
    document.getElementById('refine-btn').style.display = 'block';
}

async function modifyAddr(addr) {
    const currentVal = document.getElementById('search-value').value || searchValue;
    showInput(`修改 0x${addr}`, currentVal);
    inputCallback = async (newVal) => {
        if (newVal) {
            const result = await exec(`modify ${addr} ${newVal} ${searchType}`);
            showModal('修改结果', result);
        }
    };
}

async function lockAddr(addr) {
    const lockVal = document.getElementById('search-value').value;
    if (!lockVal) {
        showModal('提示', '请先输入锁定值到搜索框');
        return;
    }
    const result = await exec(`lock ${addr} ${lockVal} ${searchType}`);
    showModal('结果', result);
}

async function loadLocks() {
    const div = document.getElementById('lock-list');
    const result = await exec('locklist');
    
    if (!result || result.includes('No locked')) {
        div.innerHTML = '<div class="item"><span class="name">暂无锁定</span></div>';
        return;
    }
    
    const lines = result.split(/\\n|\n/).filter(l => l.trim());
    div.innerHTML = '';
    
    lines.forEach(line => {
        const parts = line.trim().split(/\s+/);
        if (parts.length >= 2) {
            const addr = parts[0];
            const val = parts.slice(1).join(' ');
            const item = document.createElement('div');
            item.className = 'item';
            item.innerHTML = `
                <span class="name">0x${addr}<br><small style="color:#8b949e">${val}</small></span>
                <button class="danger" onclick="unlockAddr('${addr}')">解锁</button>
            `;
            div.appendChild(item);
        }
    });
}

async function unlockAddr(addr) {
    const result = await exec(`unlock ${addr}`);
    showModal('结果', result);
    loadLocks();
}

// ===== 自定义弹窗 =====
let modalCallback = null;
let inputCallback = null;

function showModal(title, body) {
    document.getElementById('modal-title').textContent = title;
    document.getElementById('modal-body').textContent = body;
    document.getElementById('modal-overlay').classList.add('show');
}

function closeModal() {
    document.getElementById('modal-overlay').classList.remove('show');
}

function modalOk() {
    closeModal();
    if (modalCallback) modalCallback();
}

function showInput(title, defaultValue) {
    document.getElementById('input-title').textContent = title;
    document.getElementById('input-value').value = defaultValue || '';
    document.getElementById('input-overlay').classList.add('show');
}

function closeInput() {
    document.getElementById('input-overlay').classList.remove('show');
}

function inputOk() {
    const val = document.getElementById('input-value').value;
    closeInput();
    if (inputCallback) inputCallback(val);
}


async function doRefine() {
    const refineValue = document.getElementById('search-value').value;
    if (!refineValue) {
        showModal('提示', '请输入新值到搜索框');
        return;
    }
    
    searchValue = refineValue;
    
    const result = await exec(`refine ${refineValue} ${searchType}`);
    const lines = result.split(/\n|\\n/).filter(l => l.trim());
    
    let infoText = '筛选完成';
    for (const line of lines) {
        if (line.startsWith('OK') || line.startsWith('ERROR')) {
            infoText = line;
            break;
        }
    }
    document.getElementById('search-info').textContent = infoText;
    
    // 直接用 result 渲染地址
    const addresses = lines.filter(l => /^[0-9a-f]+$/.test(l.trim())).map(l => l.trim());
    renderAddresses(addresses);
}

function renderSearchResults(resultText) {
    const div = document.getElementById('search-results');
    div.innerHTML = '';
    console.log('renderSearchResults 收到的内容:', JSON.stringify(resultText));
    
    const results = resultText.split(/\n|\\n/).filter(l => l.trim());
    const showCount = Math.min(results.length, 100);
    
    for (let i = 0; i < showCount; i++) {
        const addr = results[i].trim();
        if (!addr || !/^[0-9a-f]+$/.test(addr)) continue;
        const item = document.createElement('div');
        item.className = 'item';
        item.innerHTML = `
            <span class="name">0x${addr}</span>
            <button onclick="modifyAddr('${addr}')">修改</button>
            <button class="warn" onclick="lockAddr('${addr}')">锁定</button>
        `;
        div.appendChild(item);
    }
    
    if (results.length > 100) {
        const more = document.createElement('div');
        more.className = 'item';
        more.innerHTML = `<span class="name">还有 ${results.length - 100} 条，继续筛选</span>`;
        div.appendChild(more);
    }
    
    if (results.length === 0) {
        div.innerHTML = '<div class="item"><span class="name">无结果</span></div>';
    }
}


function renderAddresses(addresses) {
    const div = document.getElementById('search-results');
    div.innerHTML = '';
    
    const showCount = Math.min(addresses.length, 100);
    
    for (let i = 0; i < showCount; i++) {
        const addr = addresses[i];
        const item = document.createElement('div');
        item.className = 'item';
        item.innerHTML = `
            <span class="name">0x${addr}</span>
            <button onclick="modifyAddr('${addr}')">修改</button>
            <button class="warn" onclick="lockAddr('${addr}')">锁定</button>
        `;
        div.appendChild(item);
    }
    
    if (addresses.length > 100) {
        const more = document.createElement('div');
        more.className = 'item';
        more.innerHTML = `<span class="name">还有 ${addresses.length - 100} 条，继续筛选</span>`;
        div.appendChild(more);
    }
    
    if (addresses.length === 0) {
        div.innerHTML = '<div class="item"><span class="name">无结果</span></div>';
    }
}
