document.addEventListener('DOMContentLoaded', () => {
    const TEMP_MIN = 16;
    const TEMP_MAX = 30;

    let state = {
        power: true,
        temp: 28,
        mode: 'cool',
        fan: 'high',
        swingv: 'off',
        protocol: 'DAIKIN'
    };

    // Timer and NTP sync state (synced from server via WebSocket and /api/status)
    let timerState = { active: false, hour: -1, minute: -1 };
    let ntpSynced = false;
    let deviceTime = '';

    let pendingChanges = false; // Anti-conflict flag (Race Condition)

    const wsStatus = document.getElementById('ws-status');
    const wsStatusText = document.getElementById('ws-status-text');
    const ntpStatus = document.getElementById('ntp-status');
    const ntpStatusText = document.getElementById('ntp-status-text');
    const timerNtpWarning = document.getElementById('timer-ntp-warning');

    function setWsStatus(status) {
        wsStatus.classList.remove('connecting', 'connected', 'disconnected');
        wsStatus.classList.add(status);
        if (status === 'connected') {
            wsStatusText.textContent = 'Đã kết nối';
        } else if (status === 'disconnected') {
            wsStatusText.textContent = 'Mất kết nối';
        } else {
            wsStatusText.textContent = 'Đang kết nối...';
        }
    }

    function updateNtpUI() {
        ntpStatus.classList.remove('ntp-synced', 'ntp-pending');
        if (ntpSynced) {
            ntpStatus.classList.add('ntp-synced');
            ntpStatusText.textContent = deviceTime ? `NTP ${deviceTime}` : 'NTP đã đồng bộ';
            timerNtpWarning.style.display = 'none';
        } else {
            ntpStatus.classList.add('ntp-pending');
            ntpStatusText.textContent = 'Chưa đồng bộ giờ';
            timerNtpWarning.style.display = 'block';
        }
    }

    function updateTimerBadge() {
        const badge = document.getElementById('timer-badge');
        if (timerState.active && timerState.hour >= 0) {
            const hh = String(timerState.hour).padStart(2, '0');
            const mm = String(timerState.minute).padStart(2, '0');
            badge.textContent = `${hh}:${mm}`;
            badge.style.display = 'block';
        } else {
            badge.style.display = 'none';
        }
    }

    // Apply unified state, timer, and NTP payload received from WebSocket or /api/status
    function applyServerPayload(data) {
        if (typeof data.ntpSynced === 'boolean') {
            ntpSynced = data.ntpSynced;
            deviceTime = data.deviceTime || '';
            updateNtpUI();
        }

        if (data.timer) {
            timerState = data.timer;
            updateTimerBadge();
        }

        if (pendingChanges) return; // Do not overwrite while user is interacting

        const nextState = {
            power: data.power,
            temp: data.temp,
            mode: data.mode,
            fan: data.fan,
            swingv: data.swingv,
            protocol: data.protocol
        };

        const changed = Object.keys(state).some((key) => state[key] !== nextState[key]);
        if (changed) {
            state = nextState;
            updateUI(false); // Update UI without sending commands back
        }
    }

    // Initialize WebSocket instead of polling
    let socket;
    let reconnectTimer = null;
    function initWebSocket() {
        if (reconnectTimer) {
            clearTimeout(reconnectTimer);
            reconnectTimer = null;
        }
        setWsStatus('connecting');

        // Auto-detect protocol (HTTP -> ws://, HTTPS -> wss://)
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
        const gateway = `${protocol}//${window.location.host}/ws`;
        socket = new WebSocket(gateway);

        socket.onopen = () => {
            console.log('WebSocket Connected');
            setWsStatus('connected');
        };
        socket.onclose = () => {
            console.log('WebSocket Disconnected. Reconnecting...');
            setWsStatus('disconnected');
            reconnectTimer = setTimeout(initWebSocket, 2000); // Auto-reconnect after 2 seconds
        };

        socket.onmessage = (event) => {
            try {
                const data = JSON.parse(event.data);
                applyServerPayload(data);
            } catch (e) {
                console.error('Failed to parse JSON from WebSocket', e);
            }
        };
    }

    // Load real-time AC and timer state via WebSocket
    initWebSocket();

    // Auto-sync when the user returns to the tab (prevents WebSocket hibernation)
    document.addEventListener('visibilitychange', () => {
        if (document.visibilityState === 'visible') {
            console.log('Tab active again, syncing state...');

            // 1. Fetch the latest state via HTTP as a fallback (if WS is stuck)
            fetch('/api/status')
                .then(res => res.json())
                .then(data => {
                    applyServerPayload(data);
                }).catch(err => console.log('API sync error:', err));

            // 2. Re-trigger WebSocket if it was disconnected in the background by the browser
            if (!socket || socket.readyState === WebSocket.CLOSED || socket.readyState === WebSocket.CLOSING) {
                console.log('Reconnecting WebSocket...');
                initWebSocket();
            }
        }
    });

    // Initialize DOM elements
    const tempValue = document.getElementById('temp-value');
    const btnMinus = document.getElementById('btn-minus');
    const btnPlus = document.getElementById('btn-plus');
    const btnPower = document.getElementById('btn-power');
    const statusIndicator = document.querySelector('.status-indicator');
    const protocolSelect = document.getElementById('protocol-select');
    const toastMsg = document.getElementById('toast-msg');

    // Timer elements
    const btnTimerOpen = document.getElementById('btn-timer-open');
    const btnTimerClose = document.getElementById('btn-timer-close');
    const btnTimerCancel = document.getElementById('btn-timer-cancel');
    const btnTimerStart = document.getElementById('btn-timer-start');
    const timerModal = document.getElementById('timer-modal');
    const timerAction = document.getElementById('timer-action');
    const timerTime = document.getElementById('timer-time');
    const timerRepeat = document.getElementById('timer-repeat');

    const modeBtns = document.querySelectorAll('.mode-options .opt-btn');
    const fanBtns = document.querySelectorAll('.fan-options .opt-btn');
    const swingvBtns = document.querySelectorAll('.swingv-options .opt-btn');

    // Update UI based on State
    function updateUI(shouldSend = false) {
        tempValue.textContent = state.temp;

        // Update Power
        if (state.power) {
            btnPower.classList.add('active');
            statusIndicator.classList.add('on');
        } else {
            btnPower.classList.remove('active');
            statusIndicator.classList.remove('on');
        }

        // Update Mode
        modeBtns.forEach(btn => {
            btn.classList.toggle('active', btn.dataset.val === state.mode);
        });

        // Update Fan
        fanBtns.forEach(btn => {
            btn.classList.toggle('active', btn.dataset.val === state.fan);
        });

        // Update Swing V
        swingvBtns.forEach(btn => {
            btn.classList.toggle('active', btn.dataset.val === state.swingv);
        });

        // Update Protocol
        protocolSelect.value = state.protocol;

        if (shouldSend) {
            debouncedSendControlSignal();
        }
    }

    // Debounce function to group API calls (prevents spam when holding buttons)
    let sendTimeout = null;
    function debouncedSendControlSignal() {
        pendingChanges = true; // Mark as pending changes
        if (sendTimeout) clearTimeout(sendTimeout);
        sendTimeout = setTimeout(() => {
            sendControlSignal();
        }, 400); // Wait 400ms after the last action before sending the command
    }

    // Hold logic for continuous increase/decrease
    let holdInterval;
    let holdTimeout;

    function handleHold(action) {
        stopHold();
        action(); // Execute immediately on first press
        holdTimeout = setTimeout(() => {
            holdInterval = setInterval(action, 150); // Repeat every 150ms
        }, 400); // Wait 400ms before starting the loop
    }

    function stopHold() {
        clearTimeout(holdTimeout);
        clearInterval(holdInterval);
    }

    const increaseTemp = () => {
        if (state.temp < TEMP_MAX) state.temp++;
        updateUI(true);
    };

    const decreaseTemp = () => {
        if (state.temp > TEMP_MIN) state.temp--;
        updateUI(true);
    };

    // Temperature increase event
    btnPlus.addEventListener('mousedown', () => handleHold(increaseTemp));
    btnPlus.addEventListener('mouseup', stopHold);
    btnPlus.addEventListener('mouseleave', stopHold);
    btnPlus.addEventListener('touchstart', (e) => { e.preventDefault(); handleHold(increaseTemp); });
    btnPlus.addEventListener('touchend', stopHold);
    btnPlus.addEventListener('touchcancel', stopHold);

    // Temperature decrease event
    btnMinus.addEventListener('mousedown', () => handleHold(decreaseTemp));
    btnMinus.addEventListener('mouseup', stopHold);
    btnMinus.addEventListener('mouseleave', stopHold);
    btnMinus.addEventListener('touchstart', (e) => { e.preventDefault(); handleHold(decreaseTemp); });
    btnMinus.addEventListener('touchend', stopHold);
    btnMinus.addEventListener('touchcancel', stopHold);

    // Power toggle event
    btnPower.addEventListener('click', () => {
        state.power = !state.power;
        updateUI(true);
    });

    // Mode selection event
    modeBtns.forEach(btn => {
        btn.addEventListener('click', () => {
            state.mode = btn.dataset.val;
            updateUI(true);
        });
    });

    // Fan speed selection event
    fanBtns.forEach(btn => {
        btn.addEventListener('click', () => {
            state.fan = btn.dataset.val;
            updateUI(true);
        });
    });

    // AC brand selection event
    protocolSelect.addEventListener('change', (e) => {
        state.protocol = e.target.value;
        updateUI(true);
    });

    // Vertical swing selection event
    swingvBtns.forEach(btn => {
        btn.addEventListener('click', () => {
            state.swingv = btn.dataset.val;
            updateUI(true);
        });
    });

    // Function to send control signal
    function sendControlSignal() {
        const payload = {
            protocol: state.protocol,
            power: state.power,
            temp: state.temp,
            mode: state.mode,
            fan: state.fan,
            swingv: state.swingv
        };

        fetch('/api/control', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify(payload)
        })
        .then(res => res.json())
        .then(data => {
            pendingChanges = false; // Clear flag after sending
            if (data.status !== 'success') {
                showToast(data.message || 'Lỗi gửi tín hiệu', 'var(--danger)');
            }
        })
        .catch(() => {
            pendingChanges = false; // Clear flag on request failure
            showToast('Lỗi kết nối tới Server!', 'var(--danger)');
        });
    }

    // Timer modal logic
    btnTimerOpen.addEventListener('click', () => {
        if (timerState.active && timerState.hour >= 0) {
            // Pre-fill with active timer values
            const hh = String(timerState.hour).padStart(2, '0');
            const mm = String(timerState.minute).padStart(2, '0');
            timerTime.value = `${hh}:${mm}`;
            timerAction.value = timerState.power ? 'power_on' : 'power_off';
            timerRepeat.checked = timerState.repeat || false;
        } else {
            // Default: current time + 1 hour
            const now = new Date();
            now.setHours(now.getHours() + 1);
            timerTime.value = now.toTimeString().substring(0, 5);
            timerAction.value = 'power_off';
            timerRepeat.checked = false;
        }
        timerModal.classList.add('show');
    });

    btnTimerClose.addEventListener('click', () => {
        timerModal.classList.remove('show');
    });

    btnTimerStart.addEventListener('click', () => {
        const timeVal = timerTime.value; // "HH:MM"
        if (!timeVal) {
            showToast('Vui lòng chọn thời gian!', 'var(--danger)');
            return;
        }

        const [hour, minute] = timeVal.split(':').map(Number);

        const payload = {
            protocol: state.protocol,
            power: (timerAction.value === 'power_on'),
            temp: state.temp,
            mode: state.mode,
            fan: state.fan,
            swingv: state.swingv,
            hour: hour,
            minute: minute,
            repeat: timerRepeat.checked
        };
        sendTimerSignal(payload);
        timerModal.classList.remove('show');
    });

    btnTimerCancel.addEventListener('click', () => {
        sendTimerSignal({ cancel: true });
        timerModal.classList.remove('show');
    });

    function sendTimerSignal(payload) {
        fetch('/api/timer', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(payload)
        })
        .then(res => res.json())
        .then(data => {
            showToast(data.message || 'Thành công', data.status === 'success' ? 'var(--success)' : 'var(--danger)');
            // Update local timer badge immediately on success; WebSocket broadcast also confirms it
            if (data.status === 'success') {
                if (payload.cancel) {
                    timerState = { ...timerState, active: false };
                } else {
                    timerState = {
                        ...timerState,
                        active: true,
                        hour: payload.hour,
                        minute: payload.minute,
                        repeat: payload.repeat,
                        power: payload.power
                    };
                }
                updateTimerBadge();
            }
        })
        .catch(() => {
            showToast('Lỗi kết nối API Hẹn giờ!', 'var(--danger)');
        });
    }

    // Display Toast notification
    function showToast(msg, bgColor) {
        toastMsg.textContent = msg;
        toastMsg.style.background = bgColor;
        toastMsg.classList.add('show');

        setTimeout(() => {
            toastMsg.classList.remove('show');
        }, 3000);
    }

    // Initialize UI on startup (without sending commands)
    updateUI(false);
});
