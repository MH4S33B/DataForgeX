// ============================================================================
// DataForgeX - Professional Frontend JavaScript
// ============================================================================

// State Management
const state = {
    currentPage: 'home',
    wipeInProgress: false,
    recoveryInProgress: false,
    autoscrollEnabled: true,
    recoveryData: []
};

// DOM Ready
document.addEventListener('DOMContentLoaded', initialize);

function initialize() {
    setupNavigation();
    setupWipeControls();
    setupRecoveryControls();
    setupMobileMenu();
    initializeTheme();

    // Initial log messages
    addLog('wipe-log', '[SYS] DataForgeX Wiper Module Initialized', 'system');
    addLog('wipe-log', '[RDY] Awaiting target file selection...', 'success');
    addLog('recovery-log', '[SYS] DataForgeX Recovery Module Initialized', 'system');
    addLog('recovery-log', '[RDY] Awaiting device selection...', 'success');
}

// ============================================================================
// Theme Toggle
// ============================================================================

function initializeTheme() {
    const savedTheme = localStorage.getItem('dataforgeTheme');
    // Dark theme is the default - only switch to light if explicitly saved
    if (savedTheme === 'light') {
        document.body.classList.add('light-theme');
        updateThemeIcon(true);
    } else {
        // Ensure dark theme is set
        document.body.classList.remove('light-theme');
        updateThemeIcon(false);
        // Default to dark if not set
        if (!savedTheme) {
            localStorage.setItem('dataforgeTheme', 'dark');
        }
    }
}

function toggleTheme() {
    const isLight = document.body.classList.toggle('light-theme');
    localStorage.setItem('dataforgeTheme', isLight ? 'light' : 'dark');
    updateThemeIcon(isLight);
    showToast(isLight ? 'Light theme enabled' : 'Dark theme enabled', 'info');
}

function updateThemeIcon(isLight) {
    const icon = document.getElementById('theme-icon');
    if (icon) {
        icon.className = isLight
            ? 'fas fa-sun text-yellow-400 hover:text-yellow-300'
            : 'fas fa-moon text-gray-400 hover:text-cyber-400';
    }
}

// Make toggleTheme globally available
window.toggleTheme = toggleTheme;

// ============================================================================
// Navigation
// ============================================================================

function setupNavigation() {
    const navItems = document.querySelectorAll('.nav-item');

    navItems.forEach(item => {
        item.addEventListener('click', () => {
            const page = item.getAttribute('data-page');
            switchPage(page);

            // Update active state
            navItems.forEach(nav => {
                nav.classList.remove('active', 'bg-cyber-500/10', 'text-cyber-400');
                nav.classList.add('text-gray-400', 'hover:bg-dark-600', 'hover:text-white');
            });
            item.classList.add('active', 'bg-cyber-500/10', 'text-cyber-400');
            item.classList.remove('text-gray-400', 'hover:bg-dark-600', 'hover:text-white');
        });
    });
}

function switchPage(page) {
    const pages = document.querySelectorAll('.page');
    pages.forEach(p => p.classList.remove('active'));

    const targetPage = document.getElementById(`${page}-page`);
    if (targetPage) {
        targetPage.classList.add('active');
        state.currentPage = page;
    }

    // Close mobile menu
    document.getElementById('mobile-menu').classList.add('hidden');
}

// Make switchPage globally available
window.switchPage = switchPage;

function setupMobileMenu() {
    const menuBtn = document.getElementById('mobile-menu-btn');
    const mobileMenu = document.getElementById('mobile-menu');

    menuBtn.addEventListener('click', () => {
        mobileMenu.classList.toggle('hidden');
    });
}

// ============================================================================
// Wipe Controls
// ============================================================================

function setupWipeControls() {
    const browseBtn = document.getElementById('browse-btn');
    const startWipeBtn = document.getElementById('start-wipe-btn');
    const clearLogBtn = document.getElementById('clear-wipe-log');
    const autoscrollBtn = document.getElementById('autoscroll-toggle');

    browseBtn.addEventListener('click', handleBrowse);
    startWipeBtn.addEventListener('click', handleWipe);
    clearLogBtn.addEventListener('click', () => {
        document.getElementById('wipe-log').innerHTML = '';
        addLog('wipe-log', '[SYS] Log cleared', 'system');
    });

    autoscrollBtn.addEventListener('click', () => {
        state.autoscrollEnabled = !state.autoscrollEnabled;
        autoscrollBtn.classList.toggle('bg-cyber-500/20', state.autoscrollEnabled);
        autoscrollBtn.classList.toggle('bg-dark-600', !state.autoscrollEnabled);
        showToast(state.autoscrollEnabled ? 'Auto-scroll enabled' : 'Auto-scroll disabled', 'info');
    });
}

async function handleBrowse() {
    addLog('wipe-log', '[REQ] Opening file browser...', 'info');

    try {
        const response = await fetch('/api/browse');
        const data = await response.json();

        if (data.path) {
            document.getElementById('filepath').value = data.path;
            addLog('wipe-log', `[OK] Selected: ${data.path}`, 'success');
        } else {
            addLog('wipe-log', '[WARN] No file selected', 'warning');
        }
    } catch (error) {
        addLog('wipe-log', `[ERR] Failed to open file dialog: ${error.message}`, 'error');
        showToast('Failed to open file browser', 'error');
    }
}

async function handleWipe() {
    if (state.wipeInProgress) return;

    const filepath = document.getElementById('filepath').value.trim();
    if (!filepath) {
        addLog('wipe-log', '[ERR] No file path specified!', 'error');
        showToast('Please select a file to wipe', 'error');
        return;
    }

    const methodRadios = document.getElementsByName('wipe-method');
    let selectedMethod = '0';
    methodRadios.forEach(radio => {
        if (radio.checked) selectedMethod = radio.value;
    });

    const methodNames = {
        '0': 'Single Pass (Zeros)',
        '1': 'Single Pass (Random)',
        '2': 'DoD 5220.22-M',
        '3': 'Gutmann Algorithm'
    };

    state.wipeInProgress = true;
    const startBtn = document.getElementById('start-wipe-btn');
    startBtn.disabled = true;
    startBtn.innerHTML = '<i class="fas fa-spinner fa-spin text-xl"></i><span>WIPING...</span>';

    // Show progress
    const progressContainer = document.getElementById('wipe-progress-container');
    const progressBar = document.getElementById('wipe-progress');
    const progressText = document.getElementById('wipe-progress-text');
    progressContainer.classList.remove('hidden');
    progressBar.style.width = '100%';
    progressBar.classList.add('animate-pulse');
    progressText.textContent = 'Processing...';

    addLog('wipe-log', '─'.repeat(50), 'system');
    addLog('wipe-log', '[START] Secure wipe operation initiated', 'warning');
    addLog('wipe-log', `[FILE] ${filepath}`, 'info');
    addLog('wipe-log', `[METHOD] ${methodNames[selectedMethod]}`, 'info');
    addLog('wipe-log', '[PROC] Overwriting file data...', 'info');

    try {
        const response = await fetch('/api/wipe', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
                filepath: filepath,
                method: selectedMethod
            })
        });

        const data = await response.json();

        if (data.status === 'success') {
            addLog('wipe-log', '[OK] File data overwritten successfully', 'success');
            addLog('wipe-log', '[OK] File removed from filesystem', 'success');
            addLog('wipe-log', '[DONE] Wipe operation completed', 'success');
            addLog('wipe-log', '─'.repeat(50), 'system');
            showToast('File wiped successfully!', 'success');
            progressBar.classList.remove('animate-pulse');
            progressText.textContent = 'Complete!';
        } else {
            addLog('wipe-log', `[ERR] Wipe failed: ${data.error || 'Unknown error'}`, 'error');
            showToast('Wipe operation failed', 'error');
            progressText.textContent = 'Failed';
        }
    } catch (error) {
        addLog('wipe-log', `[ERR] Connection error: ${error.message}`, 'error');
        showToast('Connection error', 'error');
    } finally {
        state.wipeInProgress = false;
        startBtn.disabled = false;
        startBtn.innerHTML = '<i class="fas fa-fire text-xl"></i><span>START SECURE WIPE</span>';

        setTimeout(() => {
            progressContainer.classList.add('hidden');
        }, 3000);
    }
}

// ============================================================================
// Recovery Controls
// ============================================================================

function setupRecoveryControls() {
    const scanBtn = document.getElementById('scan-disk-btn');
    const clearLogBtn = document.getElementById('clear-recovery-log');
    const browseDeviceBtn = document.getElementById('browse-device-btn');
    const browseImageBtn = document.getElementById('browse-image-btn');

    scanBtn.addEventListener('click', handleScan);
    clearLogBtn.addEventListener('click', () => {
        document.getElementById('recovery-log').innerHTML = '';
        addLog('recovery-log', '[SYS] Log cleared', 'system');
    });

    // Browse for disk/device
    if (browseDeviceBtn) {
        browseDeviceBtn.addEventListener('click', handleBrowseDevice);
    }

    // Browse for disk image file
    if (browseImageBtn) {
        browseImageBtn.addEventListener('click', handleBrowseImage);
    }
}

async function handleBrowseDevice() {
    addLog('recovery-log', '[REQ] Opening file browser for disk/device...', 'info');

    try {
        const response = await fetch('/api/browse');
        const data = await response.json();

        if (data.path) {
            document.getElementById('device-path').value = data.path;
            addLog('recovery-log', `[OK] Selected: ${data.path}`, 'success');
            showToast('Device/path selected', 'success');
        } else {
            addLog('recovery-log', '[WARN] No file selected', 'warning');
        }
    } catch (error) {
        addLog('recovery-log', `[ERR] Failed to open file dialog: ${error.message}`, 'error');
        showToast('Failed to open file browser', 'error');
    }
}

async function handleBrowseImage() {
    addLog('recovery-log', '[REQ] Opening file browser for disk image...', 'info');

    try {
        const response = await fetch('/api/browse');
        const data = await response.json();

        if (data.path) {
            // Set both input fields - image file path and device path
            const imageInput = document.getElementById('image-file-path');
            const deviceInput = document.getElementById('device-path');

            if (imageInput) imageInput.value = data.path;
            if (deviceInput) deviceInput.value = data.path;

            addLog('recovery-log', `[OK] Selected disk image: ${data.path}`, 'success');
            showToast('Disk image file selected', 'success');

            // Add visual feedback
            if (imageInput) {
                imageInput.classList.add('border-emerald-500');
                setTimeout(() => imageInput.classList.remove('border-emerald-500'), 2000);
            }
        } else {
            addLog('recovery-log', '[WARN] No file selected', 'warning');
        }
    } catch (error) {
        addLog('recovery-log', `[ERR] Failed to open file dialog: ${error.message}`, 'error');
        showToast('Failed to open file browser', 'error');
    }
}

async function handleScan() {
    if (state.recoveryInProgress) return;

    // Check device path first, then image file path as fallback
    let devicePath = document.getElementById('device-path').value.trim();
    const imagePath = document.getElementById('image-file-path');

    if (!devicePath && imagePath) {
        devicePath = imagePath.value.trim();
    }

    if (!devicePath) {
        addLog('recovery-log', '[ERR] No device path or image file specified!', 'error');
        showToast('Please specify a device path or select an image file', 'error');
        return;
    }

    state.recoveryInProgress = true;
    const scanBtn = document.getElementById('scan-disk-btn');
    scanBtn.disabled = true;
    scanBtn.innerHTML = '<i class="fas fa-spinner fa-spin text-xl"></i><span>SCANNING...</span>';

    // Show progress
    const progressContainer = document.getElementById('recovery-progress-container');
    const progressBar = document.getElementById('recovery-progress');
    const progressText = document.getElementById('recovery-progress-text');
    progressContainer.classList.remove('hidden');
    progressBar.style.width = '0%';
    progressText.textContent = 'Starting...';

    // Clear previous results
    document.getElementById('recovery-results').innerHTML = `
        <div class="text-center py-16">
            <div class="w-20 h-20 mx-auto mb-6 rounded-2xl bg-cyber-500/10 flex items-center justify-center animate-pulse">
                <i class="fas fa-spinner fa-spin text-4xl text-cyber-400"></i>
            </div>
            <p class="text-gray-300 font-medium mb-2">Scanning device...</p>
            <p class="text-gray-500 text-sm">Searching for file signatures</p>
            <p class="text-cyber-400 text-sm mt-4" id="scan-live-status">0% - 0 files found</p>
        </div>
    `;
    document.getElementById('results-count').innerHTML = '<i class="fas fa-spinner fa-spin text-cyber-400"></i><span>Scanning...</span>';

    addLog('recovery-log', '─'.repeat(50), 'system');
    addLog('recovery-log', '[START] Disk scan initiated', 'info');
    addLog('recovery-log', `[DEV] ${devicePath}`, 'info');
    addLog('recovery-log', '[SCAN] Searching for file signatures...', 'info');
    addLog('recovery-log', '[INFO] This may take a while for large devices...', 'warning');

    try {
        // Start the scan
        const response = await fetch('/api/scan', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ devicePath: devicePath })
        });

        const data = await response.json();

        if (data.status === 'started') {
            addLog('recovery-log', '[OK] Scan started successfully', 'success');

            // Poll for progress and results with real-time updates
            const pollForResults = async () => {
                let scanComplete = false;
                let lastFilesFound = 0;

                while (!scanComplete) {
                    await new Promise(resolve => setTimeout(resolve, 300)); // Poll every 300ms

                    try {
                        const progressRes = await fetch('/api/progress');
                        const progressData = await progressRes.json();
                        const progress = Math.min(100, Math.round(progressData.progress));
                        const filesFound = progressData.filesFound || 0;

                        progressBar.style.width = `${progress}%`;
                        progressText.textContent = `${progress}% - ${filesFound} files found`;

                        // Update live status in the results area
                        const liveStatus = document.getElementById('scan-live-status');
                        if (liveStatus) {
                            liveStatus.textContent = `${progress}% - ${filesFound} files found`;
                        }

                        // Log when new files are found
                        if (filesFound > lastFilesFound) {
                            addLog('recovery-log', `[FOUND] ${filesFound - lastFilesFound} new file(s) detected (total: ${filesFound})`, 'success');
                            lastFilesFound = filesFound;
                        }

                        if (progressData.complete) {
                            scanComplete = true;
                        }
                    } catch (e) {
                        // Ignore poll errors, continue
                    }
                }

                // Scan complete, fetch results
                try {
                    const resultsRes = await fetch('/api/results');
                    const resultsData = await resultsRes.json();

                    progressBar.style.width = '100%';
                    progressText.textContent = '100% Complete!';

                    if (resultsData.files && resultsData.files.length > 0) {
                        addLog('recovery-log', `[OK] Found ${resultsData.files.length} recoverable file(s)`, 'success');
                        resultsData.files.forEach(file => {
                            addLog('recovery-log', `[FOUND] ${file.type} at offset 0x${file.offset.toString(16).toUpperCase()} (${formatBytes(file.size)})`, 'info');
                        });
                        displayRecoveryResults(resultsData.files);
                    } else {
                        addLog('recovery-log', '[INFO] No recoverable files found in scanned region', 'warning');
                        displayRecoveryResults([]);
                    }

                    addLog('recovery-log', '[DONE] Scan complete', 'success');
                    addLog('recovery-log', '─'.repeat(50), 'system');
                    showToast(`Scan complete! Found ${resultsData.files ? resultsData.files.length : 0} files`, 'success');

                } catch (e) {
                    addLog('recovery-log', `[ERR] Failed to fetch results: ${e.message}`, 'error');
                    displayRecoveryResults([]);
                }
            };

            pollForResults();

        } else {
            addLog('recovery-log', `[ERR] Scan failed: ${data.error || 'Unknown error'}`, 'error');
            showToast('Scan failed', 'error');
        }
    } catch (error) {
        addLog('recovery-log', `[ERR] Connection error: ${error.message}`, 'error');
        showToast('Connection error', 'error');
    } finally {
        state.recoveryInProgress = false;
        scanBtn.disabled = false;
        scanBtn.innerHTML = '<i class="fas fa-radar text-xl"></i><span>SCAN DEVICE</span>';

        setTimeout(() => {
            progressContainer.classList.add('hidden');
        }, 3000);
    }
}


function displayRecoveryResults(results) {
    state.recoveryData = results;
    const container = document.getElementById('recovery-results');
    const countEl = document.getElementById('results-count');

    if (!results || results.length === 0) {
        countEl.innerHTML = '<i class="fas fa-times-circle text-red-400"></i><span>No files found</span>';
        container.innerHTML = `
            <div class="text-center py-16">
                <div class="w-20 h-20 mx-auto mb-6 rounded-2xl bg-dark-600 flex items-center justify-center">
                    <i class="fas fa-folder-open text-4xl text-dark-500"></i>
                </div>
                <p class="text-gray-400 font-medium mb-2">No recoverable files detected</p>
                <p class="text-gray-500 text-sm">Try scanning a different device or partition</p>
            </div>
        `;
        return;
    }

    countEl.innerHTML = `<i class="fas fa-check-circle text-cyber-400"></i><span>${results.length} files found</span>`;

    // Generate suggested filenames based on type and offset
    const getFileIcon = (type) => {
        const icons = {
            'JPEG': 'fa-file-image text-pink-400',
            'JPG': 'fa-file-image text-pink-400',
            'PNG': 'fa-file-image text-blue-400',
            'PDF': 'fa-file-pdf text-red-400',
            'ZIP': 'fa-file-zipper text-yellow-400',
            'ZIP/DOCX': 'fa-file-word text-blue-500',
            'GIF': 'fa-file-image text-purple-400',
            'BMP': 'fa-file-image text-orange-400',
            'ELF': 'fa-microchip text-green-400',
            'EXE': 'fa-file-code text-cyan-400',
            'MP3': 'fa-file-audio text-green-400',
            'MP4': 'fa-file-video text-purple-500',
            'WAV': 'fa-file-audio text-blue-300',
            '7Z': 'fa-file-zipper text-red-400',
            'RAR': 'fa-file-zipper text-purple-400',
        };
        return icons[type.toUpperCase()] || icons[type] || 'fa-file text-gray-400';
    };

    const getFileExtension = (type) => {
        const extensions = {
            'JPEG': '.jpg', 'JPG': '.jpg', 'PNG': '.png', 'PDF': '.pdf',
            'ZIP': '.zip', 'ZIP/DOCX': '.docx', 'GIF': '.gif', 'BMP': '.bmp',
            'ELF': '.elf', 'EXE': '.exe', 'MP3': '.mp3', 'MP4': '.mp4',
            'WAV': '.wav', '7Z': '.7z', 'RAR': '.rar'
        };
        return extensions[type.toUpperCase()] || extensions[type] || '.bin';
    };

    const getSuggestedName = (file, index) => {
        const ext = getFileExtension(file.type);
        const shortOffset = file.offset.toString(16).slice(-6).toUpperCase();
        return `recovered_${file.type.toLowerCase()}_${shortOffset}${ext}`;
    };

    container.innerHTML = `
        <!-- Recover All Button -->
        <div class="flex justify-between items-center mb-4 pb-4 border-b border-dark-600">
            <div class="flex items-center gap-2">
                <span class="px-3 py-1 bg-cyber-500/20 text-cyber-400 text-sm font-medium rounded-full">
                    <i class="fas fa-file-circle-check mr-1"></i> ${results.length} Recoverable Files
                </span>
            </div>
            <button onclick="recoverAllFiles()" class="px-4 py-2 bg-gradient-to-r from-cyber-500 to-emerald-500 hover:from-cyber-600 hover:to-emerald-600 text-white text-sm font-semibold rounded-lg transition-all hover:scale-105 flex items-center gap-2">
                <i class="fas fa-download"></i>
                Recover All
            </button>
        </div>

        <!-- Results Table -->
        <div class="overflow-x-auto">
            <table class="w-full">
                <thead>
                    <tr class="text-left text-xs text-gray-500 uppercase tracking-wider border-b border-dark-600">
                        <th class="pb-3 pl-4">File</th>
                        <th class="pb-3">Offset</th>
                        <th class="pb-3">Size</th>
                        <th class="pb-3">Type</th>
                        <th class="pb-3 pr-4 text-right">Action</th>
                    </tr>
                </thead>
                <tbody class="divide-y divide-dark-700">
                    ${results.map((file, index) => `
                        <tr class="hover:bg-dark-600/50 transition-colors group">
                            <td class="py-4 pl-4">
                                <div class="flex items-center gap-3">
                                    <div class="w-10 h-10 rounded-lg bg-dark-600 flex items-center justify-center group-hover:bg-dark-500 transition-colors">
                                        <i class="fas ${getFileIcon(file.type)} text-lg"></i>
                                    </div>
                                    <div>
                                        <p class="text-sm font-medium text-gray-200">${getSuggestedName(file, index)}</p>
                                        <p class="text-xs text-gray-500">Suggested filename</p>
                                    </div>
                                </div>
                            </td>
                            <td class="py-4">
                                <code class="text-cyber-400 text-sm font-mono bg-dark-700 px-2 py-1 rounded">0x${file.offset.toString(16).toUpperCase()}</code>
                            </td>
                            <td class="py-4">
                                <span class="text-sm text-gray-300 font-medium">${formatBytes(file.size)}</span>
                            </td>
                            <td class="py-4">
                                <span class="px-3 py-1.5 text-xs font-semibold rounded-lg bg-cyber-500/20 text-cyber-400 border border-cyber-500/30">${file.type}</span>
                            </td>
                            <td class="py-4 pr-4 text-right">
                                <button onclick="carveFile(${index})" class="px-4 py-2 bg-cyber-500 hover:bg-cyber-600 text-white text-sm font-medium rounded-lg transition-all hover:scale-105 flex items-center gap-2 ml-auto">
                                    <i class="fas fa-download"></i> Carve
                                </button>
                            </td>
                        </tr>
                    `).join('')}
                </tbody>
            </table>
        </div>
    `;
}

// Recover all files sequentially
async function recoverAllFiles() {
    if (state.recoveryData.length === 0) {
        showToast('No files to recover', 'warning');
        return;
    }

    addLog('recovery-log', '─'.repeat(50), 'system');
    addLog('recovery-log', `[BATCH] Starting batch recovery of ${state.recoveryData.length} files...`, 'info');
    showToast(`Recovering ${state.recoveryData.length} files...`, 'info');

    let successCount = 0;
    let failCount = 0;

    for (let i = 0; i < state.recoveryData.length; i++) {
        const file = state.recoveryData[i];
        const devicePath = document.getElementById('device-path').value;

        // Generate default output path
        const ext = { 'JPEG': '.jpg', 'JPG': '.jpg', 'PNG': '.png', 'PDF': '.pdf', 'ZIP': '.zip', 'GIF': '.gif', 'BMP': '.bmp', 'ELF': '.elf', 'EXE': '.exe' };
        const extension = ext[file.type.toUpperCase()] || '.bin';
        const shortOffset = file.offset.toString(16).slice(-6).toUpperCase();
        const defaultFilename = `recovered_${file.type.toLowerCase()}_${shortOffset}${extension}`;

        addLog('recovery-log', `[${i + 1}/${state.recoveryData.length}] Recovering ${defaultFilename}...`, 'info');

        try {
            const response = await fetch('/api/carve', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({
                    devicePath: devicePath,
                    offset: file.offset.toString(),
                    size: file.size.toString(),
                    type: file.type
                })
            });

            const data = await response.json();

            if (data.status === 'success') {
                addLog('recovery-log', `[OK] ${data.message}`, 'success');
                successCount++;
            } else {
                addLog('recovery-log', `[ERR] Failed: ${data.error || 'Unknown error'}`, 'error');
                failCount++;
            }
        } catch (error) {
            addLog('recovery-log', `[ERR] Connection error: ${error.message}`, 'error');
            failCount++;
        }

        // Small delay to avoid overwhelming the server
        await new Promise(resolve => setTimeout(resolve, 100));
    }

    addLog('recovery-log', '─'.repeat(50), 'system');
    addLog('recovery-log', `[DONE] Batch recovery complete: ${successCount} succeeded, ${failCount} failed`, successCount > 0 ? 'success' : 'error');
    showToast(`Recovered ${successCount} of ${state.recoveryData.length} files`, successCount > 0 ? 'success' : 'error');
}

// Make recoverAllFiles globally available
window.recoverAllFiles = recoverAllFiles;

async function carveFile(index) {
    const file = state.recoveryData[index];
    if (!file) return;

    const devicePath = document.getElementById('device-path').value;

    addLog('recovery-log', `[CARVE] Preparing to save file at offset 0x${file.offset.toString(16)}...`, 'info');
    addLog('recovery-log', `[INFO] Opening save dialog...`, 'info');

    try {
        // First, open the save dialog to let user choose where to save
        const saveDialogResponse = await fetch('/api/save-dialog', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
                type: file.type,
                offset: file.offset.toString()
            })
        });

        const saveDialogData = await saveDialogResponse.json();

        if (!saveDialogData.path || saveDialogData.path.trim() === '') {
            addLog('recovery-log', '[WARN] Save cancelled by user', 'warning');
            showToast('Save cancelled', 'warning');
            return;
        }

        const outputPath = saveDialogData.path;
        addLog('recovery-log', `[INFO] Saving to: ${outputPath}`, 'info');
        addLog('recovery-log', `[CARVE] Extracting file data...`, 'info');

        // Now perform the actual carve with the user-specified output path
        const response = await fetch('/api/carve', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
                devicePath: devicePath,
                offset: file.offset.toString(),
                size: file.size.toString(),
                type: file.type,
                outputPath: outputPath
            })
        });

        const data = await response.json();

        if (data.status === 'success') {
            addLog('recovery-log', `[OK] ${data.message}`, 'success');
            showToast('File recovered and saved successfully!', 'success');
        } else {
            addLog('recovery-log', `[ERR] Carve failed: ${data.error || 'Unknown error'}`, 'error');
            showToast('Carve failed', 'error');
        }
    } catch (error) {
        addLog('recovery-log', `[ERR] Connection error: ${error.message}`, 'error');
        showToast('Connection error', 'error');
    }
}

// Make carveFile globally available
window.carveFile = carveFile;

// ============================================================================
// Utility Functions
// ============================================================================

function addLog(logId, message, type = 'info') {
    const log = document.getElementById(logId);
    if (!log) return;

    const entry = document.createElement('div');
    entry.className = 'py-0.5';

    const colors = {
        'system': 'text-gray-600',
        'info': 'text-gray-400',
        'success': 'text-cyber-400',
        'warning': 'text-yellow-400',
        'error': 'text-red-400'
    };

    entry.innerHTML = `<span class="${colors[type] || colors.info}">${message}</span>`;
    log.appendChild(entry);

    if (state.autoscrollEnabled) {
        log.scrollTop = log.scrollHeight;
    }
}

function formatBytes(bytes) {
    if (bytes === 0) return '0 B';
    const k = 1024;
    const sizes = ['B', 'KB', 'MB', 'GB', 'TB'];
    const i = Math.floor(Math.log(bytes) / Math.log(k));
    return parseFloat((bytes / Math.pow(k, i)).toFixed(2)) + ' ' + sizes[i];
}

function showToast(message, type = 'info') {
    const container = document.getElementById('toast-container');

    const icons = {
        'success': 'fa-check-circle',
        'error': 'fa-times-circle',
        'warning': 'fa-exclamation-triangle',
        'info': 'fa-info-circle'
    };

    const colors = {
        'success': 'from-cyber-500 to-emerald-500',
        'error': 'from-red-500 to-orange-500',
        'warning': 'from-yellow-500 to-orange-500',
        'info': 'from-blue-500 to-cyan-500'
    };

    const toast = document.createElement('div');
    toast.className = `flex items-center gap-3 px-5 py-4 rounded-xl bg-gradient-to-r ${colors[type]} text-white shadow-2xl transform translate-x-full transition-all duration-500`;
    toast.innerHTML = `
        <i class="fas ${icons[type]} text-xl"></i>
        <span class="font-medium">${message}</span>
        <button onclick="this.parentElement.remove()" class="ml-2 opacity-70 hover:opacity-100">
            <i class="fas fa-times"></i>
        </button>
    `;

    container.appendChild(toast);

    // Animate in
    requestAnimationFrame(() => {
        toast.classList.remove('translate-x-full');
    });

    // Auto remove
    setTimeout(() => {
        toast.classList.add('translate-x-full', 'opacity-0');
        setTimeout(() => toast.remove(), 500);
    }, 4000);
}

// ============================================================================
// Initialize Navigation Active States
// ============================================================================

document.querySelectorAll('.nav-item').forEach(item => {
    if (item.classList.contains('active')) {
        item.classList.add('bg-cyber-500/10', 'text-cyber-400');
        item.classList.remove('text-gray-400');
    } else {
        item.classList.add('text-gray-400', 'hover:bg-dark-600', 'hover:text-white');
    }
});