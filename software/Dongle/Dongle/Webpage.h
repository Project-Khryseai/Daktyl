#pragma once
#include <pgmspace.h>
#include <stddef.h>

static const char kIndexHtml[] PROGMEM = R"DAKTYL_HTML(<!doctype html>
<html lang="en">

<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>Daktyl Config</title>
    <style>
        :root {
            --bg: #12151a;
            --panel: #1a1f27;
            --line: #2d3542;
            --fg: #e5e9f0;
            --muted: #8b95a7;
            --acc: #3b82f6;
            --ok: #22c55e;
            --cw: #38bdf8;
            --ccw: #fb923c;
            --warn: #f59e0b;
            --err: #ef4444;
        }

        * {
            box-sizing: border-box;
        }

        body {
            margin: 0;
            font: 13px/1.4 ui-monospace, SFMono-Regular, Consolas, monospace;
            background: var(--bg);
            color: var(--fg);
            padding: 10px;
        }

        .bar,
        .row {
            display: flex;
            flex-wrap: wrap;
            gap: 6px;
            align-items: center;
            margin-bottom: 6px;
        }

        .bar {
            background: var(--panel);
            border: 1px solid var(--line);
            border-radius: 6px;
            padding: 8px;
            justify-content: space-between;
            margin-bottom: 8px;
        }

        .grid {
            display: grid;
            grid-template-columns: 1.15fr 1fr;
            gap: 10px;
            align-items: start;
        }

        @media (max-width:900px) {
            .grid {
                grid-template-columns: 1fr;
            }
        }

        .panel {
            background: var(--panel);
            border: 1px solid var(--line);
            border-radius: 6px;
            padding: 10px;
            display: flex;
            flex-direction: column;
            gap: 8px;
        }

        .title {
            font-size: 11px;
            text-transform: uppercase;
            letter-spacing: .06em;
            color: var(--muted);
            display: flex;
            justify-content: space-between;
            align-items: center;
            gap: 8px;
        }

        button,
        select,
        input[type=text],
        input[type=number],
        input[type=search] {
            background: #0f1318;
            color: var(--fg);
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 4px 8px;
            font: inherit;
        }

        input:disabled,
        select:disabled,
        button:disabled {
            opacity: .5;
            cursor: not-allowed;
        }

        button {
            cursor: pointer;
        }

        button:hover:not(:disabled) {
            border-color: var(--acc);
        }

        button.primary {
            background: var(--acc);
            border-color: var(--acc);
            color: #fff;
        }

        button.danger {
            border-color: var(--err);
            color: #fca5a5;
        }

        button.danger:hover:not(:disabled) {
            background: var(--err);
            color: #fff;
        }

        button.pill {
            padding: 2px 9px;
            border-radius: 99px;
            font-size: 12px;
            display: inline-flex;
            align-items: center;
            gap: 5px;
        }

        button.pill.active {
            background: var(--acc);
            border-color: var(--acc);
            color: #fff;
        }

        .pill-del {
            display: inline-flex;
            align-items: center;
            justify-content: center;
            width: 15px;
            height: 15px;
            border-radius: 50%;
            font-size: 11px;
            line-height: 1;
            opacity: .75;
            margin-left: 2px;
        }

        .pill-del:hover {
            opacity: 1;
            background: rgba(239, 68, 68, .85);
            color: #fff;
        }

        button.lock-on {
            border-color: var(--warn);
            color: var(--warn);
        }

        button.mini {
            padding: 1px 6px;
            font-size: 11px;
        }

        .inline-add {
            display: flex;
            flex-wrap: wrap;
            gap: 6px;
            align-items: center;
            background: #0f1318;
            border: 1px solid var(--acc);
            border-radius: 4px;
            padding: 6px;
        }

        textarea {
            width: 100%;
            min-height: 230px;
            resize: vertical;
            background: #0f1318;
            color: var(--fg);
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 8px;
            font: inherit;
            tab-size: 2;
        }

        .log {
            background: #0f1318;
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 6px 8px;
            min-height: 86px;
            max-height: 145px;
            overflow: auto;
            white-space: pre;
            font-size: 12px;
        }

        .hook-rows {
            display: flex;
            flex-direction: column;
            gap: 3px;
        }

        .hk-row {
            display: grid;
            grid-template-columns: 58px 1fr 78px;
            gap: 6px;
            align-items: center;
            font-size: 11px;
        }

        .hk-trig {
            color: var(--muted);
            font-weight: 600;
        }

        .hk-badges {
            display: flex;
            flex-wrap: wrap;
            gap: 3px;
        }

        button.hk {
            padding: 1px 5px;
            font-size: 10px;
            border-radius: 3px;
            color: var(--muted);
            background: #0f1318;
            border: 1px solid var(--line);
            transition: background .12s, border-color .12s;
        }

        button.hk.vm-only {
            border-style: dashed;
        }

        button.hk.held,
        button.hk.live {
            border-color: var(--ok);
            background: rgba(34, 197, 94, .2);
            color: #86efac;
        }

        button.hk.fire {
            border-color: var(--ok);
            background: var(--ok);
            color: #0b140d;
            font-weight: 700;
        }

        button.hk.cw {
            border-color: var(--cw);
            background: var(--cw);
            color: #082032;
            font-weight: 700;
        }

        button.hk.ccw {
            border-color: var(--ccw);
            background: var(--ccw);
            color: #2b1203;
            font-weight: 700;
        }

        .hk-val {
            text-align: right;
            font-size: 11px;
            color: var(--muted);
            white-space: nowrap;
        }

        .hk-val.cw {
            color: var(--cw);
            font-weight: 700;
        }

        .hk-val.ccw {
            color: var(--ccw);
            font-weight: 700;
        }

        .hook-log {
            min-height: 54px;
            max-height: 105px;
            font-size: 11px;
            color: var(--fg);
        }

        .vars {
            display: grid;
            grid-template-columns: repeat(auto-fill, minmax(290px, 1fr));
            gap: 8px;
        }

        .var-row {
            display: grid;
            grid-template-columns: 36px minmax(0, 1fr) 64px 56px 30px 26px;
            gap: 4px;
            align-items: center;
            padding: 3px;
            border: 1px solid transparent;
            border-radius: 4px;
        }

        .var-row input {
            min-width: 0;
            width: 100%;
        }

        .var-row.locked {
            border-color: #4b3f1d;
            background: #1f1c14;
        }

        .var-live {
            text-align: right;
            color: var(--ok);
            font-size: 12px;
        }

        .live-vars {
            display: grid;
            grid-template-columns: repeat(auto-fill, minmax(150px, 1fr));
            gap: 5px;
        }

        .lv-card {
            background: #0f1318;
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 5px 7px;
            display: flex;
            justify-content: space-between;
            align-items: baseline;
            gap: 6px;
        }

        .lv-card.locked {
            border-color: var(--warn);
        }

        .lv-name {
            font-size: 11px;
            color: var(--muted);
            overflow: hidden;
            text-overflow: ellipsis;
            white-space: nowrap;
        }

        .lv-val {
            font-size: 13px;
            color: var(--ok);
            font-weight: 700;
        }

        .help-box {
            background: #0f1318;
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 8px;
            display: flex;
            flex-direction: column;
            gap: 6px;
        }

        .help-legend {
            font-size: 11px;
            color: var(--muted);
            display: flex;
            flex-wrap: wrap;
            gap: 10px;
            padding-bottom: 4px;
            border-bottom: 1px solid var(--line);
        }

        .help-list {
            max-height: 240px;
            overflow: auto;
            display: flex;
            flex-direction: column;
            gap: 3px;
        }

        .help-item {
            display: grid;
            grid-template-columns: minmax(220px, 1.25fr) 1fr;
            gap: 8px;
            align-items: center;
            padding: 4px 6px;
            border: 1px solid var(--line);
            border-radius: 4px;
            cursor: pointer;
            background: #141920;
            text-align: left;
        }

        .help-item:hover {
            border-color: var(--acc);
        }

        .help-syn {
            font-size: 12px;
        }

        .tok-kw {
            color: #93c5fd;
            font-weight: 600;
        }

        .tok-arg {
            color: #fcd34d;
            font-style: italic;
        }

        .tok-opt {
            color: #94a3b8;
        }

        .help-desc {
            color: var(--muted);
            font-size: 11px;
        }

        .dot {
            display: inline-block;
            width: 8px;
            height: 8px;
            border-radius: 50%;
            background: var(--muted);
            margin-right: 4px;
        }

        .dot.ok {
            background: var(--ok);
        }

        .dot.warn {
            background: var(--warn);
        }

        .status {
            font-size: 12px;
            color: var(--muted);
        }

        .status.err {
            color: var(--err);
        }

        .status.ok {
            color: var(--ok);
        }

        .badge {
            font-size: 10px;
            padding: 1px 5px;
            border-radius: 3px;
            border: 1px solid var(--warn);
            color: var(--warn);
        }

        .hidden {
            display: none !important;
        }

        details summary {
            cursor: pointer;
            color: var(--muted);
            font-size: 12px;
        }

        pre.preview {
            background: #0f1318;
            border: 1px solid var(--line);
            border-radius: 4px;
            padding: 8px;
            max-height: 220px;
            overflow: auto;
            margin: 6px 0 0;
            font-size: 12px;
        }

        label.chk {
            display: inline-flex;
            gap: 4px;
            align-items: center;
            cursor: pointer;
            font-size: 12px;
            color: var(--fg);
            text-transform: none;
            letter-spacing: 0;
        }
    </style>
</head>

<body>

    <div class="bar">
        <div class="row" style="margin:0">
            <strong>DAKTYL</strong>
            <select id="slotSel" title="Layout slot (0..31)"></select>
            <input id="layoutName" type="text" maxlength="19" size="12" value="BASE" placeholder="Layout name">
            <input id="layoutRgb" type="color" value="#9a0bad" title="RGB1 layout indicator color">
            <button id="dlBtn">Download .txt</button>
            <button id="upBtn">Load .txt</button>
            <input id="fileInp" type="file" accept=".txt,.cfg" class="hidden">
            <button id="defBtn">Default</button>
            <button id="clrBtn" class="danger">Clear Slot</button>
            <button id="calBtn">Calibrate HMI</button>
        </div>
        <div class="row" style="margin:0">
            <label class="chk" title="Forward HID reports &amp; HMI feedback (LED/BEEP) during Config Mode"><input
                    id="liveHid" type="checkbox">Live HID + HMI</label>
            <label class="chk" title="Drive GPIO/I2C/UART pins during Config Mode"><input id="livePhys"
                    type="checkbox">Live Phys I/O</label>
            <button id="applyBtn">Apply (RAM)</button>
            <button id="saveBtn" class="primary">Apply &amp; Save</button>
            <button id="exitBtn" class="danger">Exit</button>
            <span class="status"><span id="connDot" class="dot"></span><span id="connTxt">Offline</span></span>
        </div>
    </div>

    <div class="panel" style="margin-bottom:10px;padding:7px 10px">
        <div class="row" style="margin:0">
            <span class="title" style="margin-right:4px">Layer:</span>
            <div id="layerPills" class="row" style="margin:0;gap:5px"></div>
            <button id="addShiftBtn">+Shift</button>
            <label class="chk"><input id="showPhys" type="checkbox" checked>Physical Output
                (GPIO/I2C/UART)</label>
            <span id="capInfo" class="status" style="margin-left:auto">0/64 hooks | 0/256 steps | 0/1024 blob</span>
        </div>
        <div id="newShiftRow" class="inline-add hidden">
            <span class="status">Shift layer name:</span>
            <input id="newShiftName" type="text" maxlength="20" size="16" placeholder="e.g. nav">
            <button id="newShiftOk" class="primary">Add Shift</button>
            <button id="newShiftCancel">Cancel</button>
        </div>
    </div>

    <div class="grid">
        <div class="panel">
            <div class="title">
                <span>Code Block</span>
                <span id="blockHint" style="text-transform:none;letter-spacing:0"></span>
            </div>
            <div class="row" style="margin:0">
                <select id="trigSel" title="LAYOUT or input trigger"></select>
                <select id="hookSel" title="EventHook"></select>
                <button id="addPeriodicBtn" title="Add PERIODIC loop on current layer">+Periodic</button>
                <input id="paramMs" type="number" min="1" max="60000" style="width:74px" class="hidden"
                    title="Hold threshold or periodic interval (ms)">
                <label class="chk"
                    title="Ignore re-trigger while this hook is already running (hook flag bit 0). Distinct from SUPPRESS/UNSUPPRESS commands."><input
                        id="suppressChk" type="checkbox">no-reenter</label>
                <button id="helpBtn" style="margin-left:auto">? Keywords</button>
                <button id="delBlockBtn">Clear</button>
            </div>
            <div id="newPeriodicRow" class="inline-add hidden">
                <span class="status">Periodic on <strong id="newPeriodicLayer">base</strong>:</span>
                <input id="newPeriodicName" type="text" maxlength="24" size="14" placeholder="e.g. update_led">
                <input id="newPeriodicMs" type="number" min="1" max="60000" value="20" style="width:72px"
                    title="Interval (ms)">
                <span class="status">ms</span>
                <button id="newPeriodicOk" class="primary">Add Periodic</button>
                <button id="newPeriodicCancel">Cancel</button>
            </div>
            <textarea id="codeBox" spellcheck="false" placeholder="# One op per line, e.g.
KEY_TAP LCTRL+C
DELAY 40
CALC RED = RED + 10
CLAMP RED 0 255
LED 0 180 255"></textarea>
            <div id="statusMsg" class="status">Ready.</div>

            <div id="helpBox" class="help-box hidden">
                <div class="row" style="margin:0;justify-content:space-between">
                    <span class="status">Keyword Reference (click to insert)</span>
                    <input id="helpFilter" type="search" placeholder="Filter ops..." size="16">
                </div>
                <div class="help-legend">
                    <span><span class="tok-kw">KEYWORD</span> = type as-is</span>
                    <span><span class="tok-arg">&lt;param&gt;</span> = replace with your var / value</span>
                    <span><span class="tok-opt">[opt]</span> = optional</span>
                </div>
                <div id="helpCats" class="row" style="margin:0;gap:4px"></div>
                <div id="helpList" class="help-list"></div>
                <div class="help-desc">
                    <strong>Keys:</strong> A..Z, 0..9, F1..F12, ENTER, ESC, TAB, SPACE, BKSP / BACKSPACE, DELETE, UP,
                    DOWN,
                    LEFT, RIGHT &middot;
                    <strong>Mods:</strong> LCTRL LSHIFT LALT LGUI RCTRL RSHIFT RALT RGUI &middot;
                    <strong>Mouse:</strong> LEFT RIGHT MIDDLE &middot;
                    <strong>Media:</strong> PLAY_PAUSE NEXT PREV STOP MUTE VOL_UP VOL_DOWN
                </div>
            </div>
        </div>

        <div style="display:flex;flex-direction:column;gap:10px">
            <div class="panel">
                <div class="title">
                    <span>HMI Input State — EventHooks</span>
                    <span style="display:inline-flex;gap:8px;align-items:center;text-transform:none;letter-spacing:0">
                        <span id="dbgAge"></span>
                        <button id="clearHookLogBtn" class="mini" title="Clear recent EventHook feed">Clear</button>
                    </span>
                </div>
                <div id="sensorState" style="font-size:11px;color:var(--muted);white-space:pre">BTNS: 0x00 | ENC1:
                    reserved (system layout/config)</div>
                <div id="hookRows" class="hook-rows"></div>
                <div id="hookLog" class="log hook-log">(waiting for live input events from /api/status)</div>
            </div>

            <div class="panel">
                <div class="title">
                    <span>Variables (R0..R15) <span id="freezeBadge" class="badge hidden">FROZEN</span></span>
                    <span style="display:inline-flex;gap:10px;align-items:center">
                        <label class="chk"><input id="lockedOnly" type="checkbox">Locked only</label>
                        <label class="chk"><input id="freezeVars" type="checkbox">Freeze</label>
                    </span>
                </div>
                <div id="liveVarsBox" class="live-vars"></div>
            </div>

            <div class="panel">
                <div class="title"><span>Dongle Output — HID + HMI</span><span id="hidMode">dry-run</span></div>
                <div id="hidLog" class="log">(waiting for status)</div>
            </div>

            <div id="physPanel" class="panel">
                <div class="title"><span>Physical Output — GPIO / I2C / UART</span><span id="physMode">dry-run</span>
                </div>
                <div id="physLog" class="log">(waiting for status)</div>
            </div>
        </div>
    </div>

    <div class="panel" style="margin-top:10px">
        <div class="title">
            <span>Variables (mapped to R0..R15) — lock freezes editing &amp; pins to Live Preview</span>
            <button id="addVarBtn">+Add Var</button>
        </div>
        <div id="varsGrid" class="vars"></div>
    </div>

    <div class="panel" style="margin-top:10px">
        <div class="title">
            <span>Binary Blob (I2C_WRITE / UART_WRITE hex bytes)</span>
            <span id="blobLen">0 / 1024 B</span>
        </div>
        <textarea id="blobHex" spellcheck="false" style="min-height:58px" placeholder="48 49 0A"></textarea>
    </div>

    <div class="panel" style="margin-top:10px">
        <details id="previewDet">
            <summary>Full layout .txt preview (generated single file)</summary>
            <pre id="txtPreview" class="preview"></pre>
        </details>
    </div>

    <div id="foot" class="status" style="margin-top:8px;font-size:11px">STA -- | AP 192.168.4.1 | Allowed GPIO: --</div>

    <script>
        const HOOKS = {
            LAYOUT: ['ON_ENTER', 'ON_EXIT'],
            BTN_1: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            BTN_2: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            BTN_3: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            BTN_4: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            SPDT: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            ENC_SW: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            JOY_SW: ['ON_PRESS', 'ON_RELEASE', 'ON_HOLD'],
            ENC: ['ON_CW', 'ON_CCW', 'ON_CHANGE'],
            JOY: ['ON_CHANGE'],
            PAD: ['ON_TAP', 'ON_TAP_2', 'ON_CHANGE'],
        };
        const INPUT_TRIGS = Object.keys(HOOKS).filter(k => k !== 'LAYOUT');
        const BTN_TRIGS = ['SPDT', 'BTN_4', 'BTN_3', 'BTN_2', 'BTN_1', 'ENC_SW', 'JOY_SW'];
        const BTN_BITS = { SPDT: 0, BTN_4: 1, BTN_3: 2, BTN_2: 3, BTN_1: 4, ENC_SW: 6, JOY_SW: 7 };
        const INPUT_ROWS = ['LAYOUT', 'SPDT', 'BTN_1', 'BTN_2', 'BTN_3', 'BTN_4', 'ENC', 'ENC_SW', 'JOY', 'JOY_SW', 'PAD'];
        const RESERVED_LAYERS = ['base', 'layout'];
        const MAX_LAYERS = 8, MAX_SHIFTS = MAX_LAYERS - 1, MAX_VARS = 16, MAX_SLOTS = 32;
        const PULSE_MS = 650, MAX_HOOK_LOG = 8;
        const IS_FILE = location.protocol === 'file:';

        const KW_HELP = [
            { c: 'HID', s: 'KEY_TAP <mod+key>', d: 'Tap key or combo (also accepts space, e.g. KEY_TAP LCTRL+C or LCTRL C). Keys: A..Z, 0..9, F1..F12, ENTER, ESC, TAB, SPACE, BKSP/BACKSPACE, DELETE, arrows' },
            { c: 'HID', s: 'KEY_DOWN <mod+key>', d: 'Hold modifier/key down. e.g. KEY_DOWN LSHIFT' },
            { c: 'HID', s: 'KEY_UP <mod+key>', d: 'Release modifier/key. e.g. KEY_UP LSHIFT' },
            { c: 'HID', s: 'MOUSE_MOVE <dx> <dy>', d: 'Move cursor (both vars or both immediates). e.g. MOUSE_MOVE 10 0' },
            { c: 'HID', s: 'MOUSE_SCROLL <w> [hw]', d: 'Scroll wheel (vars or immediates — do not mix). e.g. MOUSE_SCROLL -1 0' },
            { c: 'HID', s: 'MOUSE_CLICK <LEFT|RIGHT|MIDDLE>', d: 'Click mouse button. e.g. MOUSE_CLICK LEFT' },
            { c: 'HID', s: 'MOUSE_DOWN <LEFT|RIGHT|MIDDLE>', d: 'Hold mouse button. e.g. MOUSE_DOWN LEFT' },
            { c: 'HID', s: 'MOUSE_UP <LEFT|RIGHT|MIDDLE>', d: 'Release mouse button. e.g. MOUSE_UP LEFT' },
            { c: 'HID', s: 'MEDIA <media_key>', d: 'Consumer key (PLAY_PAUSE, NEXT, PREV, STOP, MUTE, VOL_UP, VOL_DOWN)' },

            { c: 'Flow', s: 'DELAY <ms>', d: 'Wait <ms> milliseconds (aliases: WAIT_MS, SLEEP, WAIT). e.g. DELAY 40' },
            { c: 'Flow', s: 'SHIFT_ON <layer>', d: 'Enable named shift layer (L1..L7). Alias: LAYER_SET' },
            { c: 'Flow', s: 'SHIFT_OFF <layer>', d: 'Disable named shift layer (L1..L7). Alias: LAYER_CLEAR' },
            { c: 'Flow', s: 'SHIFT_TOGGLE <layer>', d: 'Toggle named shift layer (L1..L7). Alias: LAYER_TOGGLE' },
            { c: 'Flow', s: 'STOP_HOOK <MATCH_PRESS|idx>', d: 'Cancel matching PRESS hook (or explicit hook index)' },
            { c: 'Flow', s: 'SUPPRESS <trigger> [hook]', d: 'Block matching hook(s) from triggering on all layers (already-running finishes). Optional layer prefix: SUPPRESS <layer> <trigger> [hook]' },
            { c: 'Flow', s: 'SUPPRESS PERIODIC <name>', d: 'Block matching PERIODIC loop(s) from triggering on all layers (optional layer prefix: SUPPRESS <layer> PERIODIC <name>)' },
            { c: 'Flow', s: 'UNSUPPRESS <trigger> [hook]', d: 'Re-enable matching hook(s) (optional layer prefix: UNSUPPRESS <layer> <trigger> [hook])' },
            { c: 'Flow', s: 'UNSUPPRESS PERIODIC <name>', d: 'Re-enable matching PERIODIC loop(s) (optional layer prefix: UNSUPPRESS <layer> PERIODIC <name>)' },
            { c: 'Flow', s: 'IF <var> <cmp> <number>', d: 'Enter if condition holds (cmp: EQ NE GT LT GTE LTE BIT_SET BIT_CLR == != > < >= <=)' },
            { c: 'Flow', s: 'REPEAT <n>', d: 'Unrolled compile-time repeat (max 64); close with END' },
            { c: 'Flow', s: 'END', d: 'Close IF or REPEAT' },
            { c: 'Flow', s: 'NOP', d: 'No-op step' },

            { c: 'Vars', s: 'READ_INPUT <var> <SRC>', d: 'Read HMI input into <var>. Alias: REG_READ_INPUT. e.g. READ_INPUT dx ENC_D' },
            { c: 'Vars', s: 'SET <var> = <val|var>', d: 'Assign int32 literal or another var. Alias: REG_SET. e.g. SET RED = 50' },
            { c: 'Vars', s: 'CALC <var> = <var> <op> <val|var>', d: 'In-place op on <var> (+ - * / % & | ^ << >>). e.g. CALC RED = RED + 10' },
            { c: 'Vars', s: 'CLAMP <var> <min> <max>', d: 'Limit <var> to [<min>, <max>]. Alias: REG_CLAMP' },
            { c: 'Vars', s: 'MAP <var> = <var> <inLo> <inHi> <outLo> <outHi>', d: 'Rescale a value from one range to another (integers, no clamping)' },

            { c: 'IO', s: 'LED <r> <g> <b>', d: 'Set HMI user RGB2 (all 3 vars, or all 3 immediates 0..255 — do not mix)' },
            { c: 'IO', s: 'BEEP <freqHz> <ms>', d: 'Play piezo tone on HMI. Alias: HMI_BEEP. e.g. BEEP 1200 40' },
            { c: 'IO', s: 'GPIO_MODE <pin> <mode>', d: 'Pin mode: 1=IN 3=OUT 5=IN_PULLUP 9=IN_PULLDOWN' },
            { c: 'IO', s: 'GPIO_SET <pin> <0|1>', d: 'Drive allowed dongle GPIO pin. e.g. GPIO_SET 6 1' },
            { c: 'IO', s: 'GPIO_READ <pin> <var>', d: 'Read allowed dongle GPIO pin into <var>' },
            { c: 'IO', s: 'I2C_READ_REG <addr> <reg> <var> <len> [USE_REG] [BE] [SEXT]', d: 'Read I2C register into <var>' },
            { c: 'IO', s: 'I2C_WRITE_REG <addr> <reg> <var> <len> [BE]', d: 'Write <var> (1..4 B) to I2C register' },
            { c: 'IO', s: 'I2C_WRITE <addr> <blobOff> <len>', d: 'Write bytes from Binary Blob to I2C' },
            { c: 'IO', s: 'UART_WRITE <0|1> <blobOff> <len>', d: 'Write bytes from Binary Blob to UART0/1' },
            { c: 'IO', s: 'UART_READ_BYTE <0|1> <var>', d: 'Read byte from UART0/1 into <var>' },
            { c: 'IO', s: 'REG_LOG <ch> <var>', d: 'Print <var> to dongle Phys/Reg log ring' },

            { c: 'Inputs', s: 'JOY_X', d: 'READ_INPUT source: Joystick X', inl: true },
            { c: 'Inputs', s: 'JOY_Y', d: 'READ_INPUT source: Joystick Y', inl: true },
            { c: 'Inputs', s: 'ENC_D', d: 'READ_INPUT source: User encoder delta', inl: true },
            { c: 'Inputs', s: 'PAD_CNT', d: 'READ_INPUT source: Trackpad touch count (0..2)', inl: true },
            { c: 'Inputs', s: 'PAD_X', d: 'READ_INPUT source: Trackpad X position', inl: true },
            { c: 'Inputs', s: 'PAD_Y', d: 'READ_INPUT source: Trackpad Y position', inl: true },
            { c: 'Inputs', s: 'PAD_DX', d: 'READ_INPUT source: Trackpad delta X', inl: true },
            { c: 'Inputs', s: 'PAD_DY', d: 'READ_INPUT source: Trackpad delta Y', inl: true },
            { c: 'Inputs', s: 'BTN_MASK', d: 'READ_INPUT source: 7-bit calibrated button mask', inl: true },
        ];
        const HELP_CATS = ['All', 'HID', 'Flow', 'Vars', 'IO', 'Inputs'];

        const $ = id => document.getElementById(id);
        const mkEmpty = (slot = 0, name = 'BASE') => ({
            slot, name, rgb: [154, 11, 173], layers: ['base'], vars: [], extras: [],
            blocks: {}, params: {}, suppress: {}, blobHex: ''
        });

        let curSlot = 0;
        let catalog = Array.from({ length: MAX_SLOTS }, (_, i) => ({
            slot: i, used: i === 0, name: i === 0 ? 'BASE' : '', rgb: [154, 11, 173]
        }));
        const localCache = {};
        let state = mkEmpty(0, 'BASE');
        let curLayer = 'base', curTrig = 'BTN_1', curHook = 'ON_PRESS';
        let liveUsr = [], frozenUsr = [];
        let helpCat = 'All';

        let prevBtns = 0, btnDownAt = {}, holdFired = {};
        const hookPulse = {}, hookHeld = {}, hookLog = [];

        const rgbToHex = rgb => '#' + (rgb || [154, 11, 173]).map(v => Math.max(0, Math.min(255, v | 0)).toString(16).padStart(2, '0')).join('');
        const hexToRgb = hex => [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16) || 0);
        const isPeriodicSel = () => curTrig === 'LAYOUT' && curHook.startsWith('PERIODIC:');
        const validName = s => /^[a-zA-Z_][a-zA-Z0-9_]*$/.test(s);
        const needsMs = h => h === 'ON_HOLD' || h.startsWith('PERIODIC:');
        const blockKey = (layer, trig, hook) => `${layer}:${trig}:${hook}`;

        function getPeriodics(layer) {
            const pfx = `${layer}:LAYOUT:PERIODIC:`;
            return Object.keys(state.blocks).filter(k => k.startsWith(pfx)).map(k => k.slice(pfx.length));
        }

        function getHooksFor(trig, layer = curLayer) {
            return trig === 'LAYOUT'
                ? [...HOOKS.LAYOUT, ...getPeriodics(layer).map(n => `PERIODIC:${n}`)]
                : (HOOKS[trig] || HOOKS.BTN_1);
        }

        function periodicLabel(layer, name) {
            const k = `${layer}:LAYOUT:PERIODIC:${name}`;
            const ms = state.params[k] || 20;
            const empty = !(state.blocks[k] || '').trim() ? ', empty' : '';
            return `PERIODIC: ${name} (${ms}ms${empty})`;
        }

        function setStatus(msg, cls = '') {
            const el = $('statusMsg');
            el.textContent = msg;
            el.className = 'status ' + cls;
        }

        function addPeriodicParsed(s, lay, msRaw, nameRaw) {
            const ms = Math.max(1, Math.min(60000, parseInt(msRaw, 10) || 20));
            let nm = nameRaw && validName(nameRaw) ? nameRaw : '';
            if (!nm) {
                let n = 1;
                while (`${lay}:LAYOUT:PERIODIC:p${n}` in s.blocks) ++n;
                nm = `p${n}`;
            }
            const key = `${lay}:LAYOUT:PERIODIC:${nm}`;
            s.params[key] = ms;
            return key;
        }

        function parseLayout(text) {
            const s = mkEmpty(curSlot, state.name);
            const droppedLayers = new Set();
            const tryAddLayer = lay => {
                if (lay === 'base' || RESERVED_LAYERS.includes(lay.toLowerCase()) || s.layers.includes(lay)) return;
                if (s.layers.length < MAX_LAYERS) s.layers.push(lay);
                else droppedLayers.add(lay);
            };
            let target = null, key = null, skipSection = false;
            for (const raw of text.split(/\r?\n/)) {
                const t = raw.trim();
                const sec = t.match(/^\[([^\]]+)\]$/);
                if (sec) {
                    skipSection = false;
                    const p = sec[1].trim().split(/\s+/);
                    const p0 = (p[0] || '').toUpperCase();
                    const p1 = (p[1] || '').toUpperCase();
                    if (p0 === 'MACRO') {
                        target = null; key = null; skipSection = true;
                    } else if (p0 === 'LAYOUT' && p[1]) {
                        const hk = p1;
                        key = hk === 'PERIODIC' ? addPeriodicParsed(s, 'base', p[2], p[3]) : `base:LAYOUT:${hk}`;
                        target = s.blocks; target[key] = target[key] || [];
                    } else if (p1 === 'LAYOUT' && p[2]) {
                        const lay = p[0];
                        tryAddLayer(lay);
                        const hk = p[2].toUpperCase();
                        key = hk === 'PERIODIC' ? addPeriodicParsed(s, lay, p[3], p[4]) : `${lay}:LAYOUT:${hk}`;
                        target = s.blocks; target[key] = target[key] || [];
                    } else if (p.length >= 3) {
                        const lay = p[0], trig = p1, hook = p[2].toUpperCase();
                        tryAddLayer(lay);
                        target = s.blocks; key = `${lay}:${trig}:${hook}`; target[key] = target[key] || [];
                        if (p[3] && !isNaN(+p[3])) s.params[key] = parseInt(p[3], 10);
                        if (p.slice(3).some(x => x.toUpperCase() === 'SUPPRESS')) s.suppress[key] = true;
                    } else { target = null; key = null; }
                    if (key && p.some(x => x.toUpperCase() === 'SUPPRESS')) s.suppress[key] = true;
                    continue;
                }
                if (target) { target[key].push(raw); continue; }
                if (skipSection) continue;
                if (!t) continue;
                let m;
                if (/^SLOT\s+\d+/i.test(t)) continue;
                else if ((m = t.match(/^NAME\s+(.+)/i))) s.name = m[1].trim().slice(0, 19);
                else if ((m = t.match(/^RGB\s+(\d+)\s+(\d+)\s+(\d+)/i))) s.rgb = [+m[1], +m[2], +m[3]];
                else if ((m = t.match(/^SHIFT\s+(\S+)/i))) tryAddLayer(m[1]);
                else if ((m = t.match(/^BLOB\s+(.+)/i))) s.blobHex = (s.blobHex ? s.blobHex + ' ' : '') + m[1].trim();
                else if ((m = t.match(/^VAR\s+(\w+)\s*=\s*(.+)/i))) { if (s.vars.length < MAX_VARS) s.vars.push({ name: m[1], init: 0, locked: false }); }
                else s.extras.push(raw);
            }
            for (const map of [s.blocks]) {
                for (const k of Object.keys(map)) map[k] = map[k].join('\n').replace(/\s+$/, '');
            }
            if (!s.name) s.name = `SLOT_${curSlot}`;
            s._droppedLayers = [...droppedLayers];
            return s;
        }

        function serializeObj(s) {
            const blobLine = (s.blobHex || '').replace(/\s+/g, ' ').trim();
            const out = [
                `SLOT ${curSlot}`,
                `NAME ${s.name.slice(0, 19) || 'UNNAMED'}`,
                `RGB ${s.rgb[0]} ${s.rgb[1]} ${s.rgb[2]}`,
                ...s.layers.filter(l => l !== 'base').map(l => `SHIFT ${l}`),
                ...(blobLine ? [`BLOB ${blobLine}`] : []),
                ...s.extras,
                ...s.vars.filter(v => validName(v.name)).map(v => `VAR ${v.name} = ${v.init === '' ? '0' : v.init}`),
            ];
            for (const k of Object.keys(s.blocks)) {
                const body = (s.blocks[k] || '').trimEnd();
                if (!body.trim()) continue;
                const parts = k.split(':');
                const sup = s.suppress[k] ? ' SUPPRESS' : '';
                if (parts[1] === 'LAYOUT' && parts[2] === 'PERIODIC' && parts[3]) {
                    out.push('', `[${parts[0]} LAYOUT PERIODIC ${s.params[k] || 20} ${parts[3]}${sup}]`, body);
                } else if (parts[1] === 'LAYOUT') {
                    out.push('', `[${parts[0]} LAYOUT ${parts[2]}${sup}]`, body);
                } else {
                    const [lay, trig, hook] = parts;
                    const ms = hook === 'ON_HOLD' ? ` ${s.params[k] || 500}` : '';
                    out.push('', `[${lay} ${trig} ${hook}${ms}${sup}]`, body);
                }
            }
            return out.join('\n') + '\n';
        }

        function saveEditorToState() {
            const txt = $('codeBox').value;
            const k = blockKey(curLayer, curTrig, curHook);
            state.blocks[k] = txt;
            state.suppress[k] = $('suppressChk').checked;
            if (needsMs(curHook)) {
                state.params[k] = Math.max(1, parseInt($('paramMs').value, 10) || (curHook.startsWith('PERIODIC:') ? 20 : 500));
            }
            if ($('blobHex')) state.blobHex = $('blobHex').value;
            localCache[curSlot] = serializeObj(state);
        }

        function renderSyntax(el, str) {
            const re = /(\[[^\]]+\]|<[^>]+>)/g;
            let last = 0, m;
            while ((m = re.exec(str)) !== null) {
                if (m.index > last) {
                    const sp = document.createElement('span');
                    sp.className = 'tok-kw';
                    sp.textContent = str.slice(last, m.index);
                    el.appendChild(sp);
                }
                const sp = document.createElement('span');
                sp.className = m[0][0] === '<' ? 'tok-arg' : 'tok-opt';
                sp.textContent = m[0];
                el.appendChild(sp);
                last = re.lastIndex;
            }
            if (last < str.length) {
                const sp = document.createElement('span');
                sp.className = 'tok-kw';
                sp.textContent = str.slice(last);
                el.appendChild(sp);
            }
        }

        function insertKeyword(snippet, inline) {
            const ta = $('codeBox');
            const start = ta.selectionStart ?? ta.value.length;
            const end = ta.selectionEnd ?? ta.value.length;
            const before = ta.value.slice(0, start);
            const after = ta.value.slice(end);
            const ins = inline
                ? snippet
                : (before && !before.endsWith('\n') ? '\n' : '') + snippet + (after && !after.startsWith('\n') ? '\n' : '');
            ta.value = before + ins + after;
            const arg = ins.match(/<[^>]+>/);
            if (arg) {
                ta.setSelectionRange(start + arg.index, start + arg.index + arg[0].length);
            } else {
                const pos = start + ins.length;
                ta.setSelectionRange(pos, pos);
            }
            ta.focus();
            saveEditorToState();
            refreshPreview();
            if (isPeriodicSel()) renderHooks();
        }

        function renderHookMatrix() {
            const box = $('hookRows');
            box.innerHTML = '';
            for (const t of INPUT_ROWS) {
                const row = document.createElement('div');
                row.className = 'hk-row';
                const lbl = document.createElement('span');
                lbl.className = 'hk-trig';
                lbl.textContent = t;
                lbl.title = t === 'LAYOUT' ? `Layer: ${curLayer}` : t;
                const badges = document.createElement('div');
                badges.className = 'hk-badges';
                for (const h of getHooksFor(t, curLayer)) {
                    const b = document.createElement('button');
                    b.type = 'button';
                    const vmOnly = t === 'LAYOUT' || (t === 'PAD' && (h === 'ON_TAP' || h === 'ON_TAP_2'));
                    b.className = 'hk' + (vmOnly ? ' vm-only' : '');
                    b.id = `hk_${t}_${h}`;
                    b.dataset.trig = t;
                    b.dataset.hook = h;
                    if (t === 'LAYOUT' && h.startsWith('PERIODIC:')) {
                        const nm = h.slice(9);
                        const ms = state.params[`${curLayer}:LAYOUT:PERIODIC:${nm}`] || 20;
                        b.textContent = `P:${nm} ${ms}ms`;
                        b.title = `Edit ${curLayer} PERIODIC "${nm}" (${ms}ms)`;
                    } else {
                        b.textContent = h;
                        b.title = `Edit ${curLayer} ${t} ${h}`;
                    }
                    b.onclick = () => {
                        saveEditorToState();
                        curTrig = t; curHook = h;
                        renderLayers(); renderTrigs(); renderHooks(); loadEditor();
                    };
                    badges.appendChild(b);
                }
                const val = document.createElement('span');
                val.className = 'hk-val';
                val.id = `hval_${t}`;
                if (t === 'LAYOUT') val.textContent = curLayer;
                row.append(lbl, badges, val);
                box.appendChild(row);
            }
        }

        function fireHook(trig, hook, detail = '', log = true) {
            hookPulse[`${trig}:${hook}`] = performance.now() + PULSE_MS;
            if (!log) return;
            const ts = new Date().toTimeString().slice(0, 8);
            hookLog.push(`${ts}  ${trig.padEnd(6, ' ')} ${hook}${detail ? ` (${detail})` : ''}`);
            if (hookLog.length > MAX_HOOK_LOG) hookLog.shift();
            const el = $('hookLog');
            el.textContent = hookLog.join('\n');
            el.scrollTop = el.scrollHeight;
        }

        function paintHooks() {
            const now = performance.now();
            document.querySelectorAll('button.hk').forEach(el => {
                const k = `${el.dataset.trig}:${el.dataset.hook}`;
                const isFire = (hookPulse[k] || 0) > now;
                const isHeld = !!hookHeld[k];
                el.classList.toggle('fire', isFire);
                el.classList.toggle('held', !isFire && isHeld);
                el.classList.toggle('cw', isFire && el.dataset.hook === 'ON_CW');
                el.classList.toggle('ccw', isFire && el.dataset.hook === 'ON_CCW');
            });
        }

        function updateLiveButtons(mask) {
            const now = performance.now();
            $('sensorState').textContent = `BTNS: 0x${(mask >>> 0).toString(16).toUpperCase().padStart(2, '0')} | ENC1: reserved (system layout/config)`;
            for (const t of BTN_TRIGS) {
                const bit = BTN_BITS[t];
                const down = (mask & (1 << bit)) !== 0;
                const was = (prevBtns & (1 << bit)) !== 0;
                if (down && !was) {
                    btnDownAt[t] = now; holdFired[t] = false;
                    fireHook(t, 'ON_PRESS');
                } else if (!down && was) {
                    btnDownAt[t] = 0; holdFired[t] = false;
                    hookHeld[`${t}:ON_HOLD`] = false;
                    fireHook(t, 'ON_RELEASE');
                }
                hookHeld[`${t}:ON_PRESS`] = down;
                if (down && !holdFired[t]) {
                    const holdMs = state.params[blockKey(curLayer, t, 'ON_HOLD')]
                        || state.params[blockKey('base', t, 'ON_HOLD')] || 500;
                    if (now - (btnDownAt[t] || now) >= holdMs) {
                        holdFired[t] = true;
                        hookHeld[`${t}:ON_HOLD`] = true;
                        fireHook(t, 'ON_HOLD', `${holdMs}ms`);
                    }
                }
                const bv = $(`hval_${t}`);
                if (bv) bv.textContent = down ? (holdFired[t] ? 'HOLD' : 'DOWN') : '';
            }
            prevBtns = mask;
            paintHooks();
        }

        function renderSlots() {
            const sel = $('slotSel');
            sel.innerHTML = '';
            for (const it of catalog) {
                const o = document.createElement('option');
                o.value = it.slot;
                o.textContent = `${String(it.slot).padStart(2, '0')} - ${it.used ? it.name : '(empty)'}`;
                if (it.slot === curSlot) o.selected = true;
                sel.appendChild(o);
            }
        }

        function renderLayers() {
            const box = $('layerPills');
            box.innerHTML = '';
            state.layers.forEach((lay, idx) => {
                const b = document.createElement('button');
                b.type = 'button';
                b.className = 'pill' + (lay === curLayer ? ' active' : '');
                b.title = `Layer L${idx}`;
                const txt = document.createElement('span');
                txt.textContent = lay;
                b.appendChild(txt);
                if (lay !== 'base') {
                    const x = document.createElement('span');
                    x.textContent = '×';
                    x.className = 'pill-del';
                    x.title = `Remove shift layer "${lay}"`;
                    x.onclick = e => {
                        e.stopPropagation();
                        if (!confirm(`Delete shift layer "${lay}" and all its hooks?`)) return;
                        state.layers = state.layers.filter(l => l !== lay);
                        for (const k of Object.keys(state.blocks)) {
                            if (k.startsWith(`${lay}:`)) delete state.blocks[k];
                        }
                        if (curLayer === lay) curLayer = 'base';
                        renderLayers(); renderHooks(); renderHookMatrix(); loadEditor(); refreshPreview();
                        setStatus(`Removed shift layer "${lay}".`);
                    };
                    b.appendChild(x);
                }
                b.onclick = () => {
                    saveEditorToState();
                    curLayer = lay;
                    renderLayers(); renderHooks(); renderHookMatrix(); loadEditor();
                };
                box.appendChild(b);
            });
            $('addShiftBtn').disabled = state.layers.length >= MAX_LAYERS;
        }

        function renderTrigs() {
            const sel = $('trigSel');
            sel.innerHTML = '';
            const addGrp = (label, opts) => {
                const g = document.createElement('optgroup');
                g.label = label;
                for (const [val, txt] of opts) {
                    const o = document.createElement('option');
                    o.value = val; o.textContent = txt;
                    if (val === curTrig) o.selected = true;
                    g.appendChild(o);
                }
                sel.appendChild(g);
            };
            addGrp('Lifecycle (per layer)', [['LAYOUT', 'LAYOUT']]);
            addGrp('Inputs', INPUT_TRIGS.map(t => [t, t]));
        }

        function renderHooks() {
            const sel = $('hookSel');
            sel.innerHTML = '';
            sel.disabled = false;
            $('suppressChk').disabled = false;
            const list = getHooksFor(curTrig, curLayer);
            if (!list.includes(curHook)) curHook = list[0];
            for (const h of list) {
                const o = document.createElement('option');
                o.value = h;
                o.textContent = (curTrig === 'LAYOUT' && h.startsWith('PERIODIC:'))
                    ? periodicLabel(curLayer, h.slice(9))
                    : h;
                if (h === curHook) o.selected = true;
                sel.appendChild(o);
            }
            if (curTrig === 'LAYOUT') {
                const add = document.createElement('option');
                add.value = '__NEW_PERIODIC__';
                add.textContent = '+ New Periodic...';
                sel.appendChild(add);
            }
            const showMs = needsMs(curHook);
            $('paramMs').classList.toggle('hidden', !showMs);
            $('paramMs').title = isPeriodicSel() ? 'Periodic interval (ms)' : 'Hold threshold (ms)';
            $('delBlockBtn').textContent = isPeriodicSel() ? 'Del Periodic' : 'Clear';
            if (curTrig === 'LAYOUT') {
                $('blockHint').textContent = isPeriodicSel()
                    ? `${curLayer} periodic loop (${state.params[blockKey(curLayer, curTrig, curHook)] || 20} ms)`
                    : `${curLayer} layer lifecycle`;
            } else {
                $('blockHint').textContent = curLayer === 'base'
                    ? 'base layer'
                    : `${curLayer} override (NONE blocks base)`;
            }
        }

        function loadEditor() {
            const k = blockKey(curLayer, curTrig, curHook);
            $('codeBox').value = state.blocks[k] || '';
            $('suppressChk').checked = !!state.suppress[k];
            if (needsMs(curHook)) $('paramMs').value = state.params[k] || (isPeriodicSel() ? 20 : 500);
            refreshPreview();
        }

        function renderLiveVars() {
            const box = $('liveVarsBox');
            box.innerHTML = '';
            const src = $('freezeVars').checked ? frozenUsr : liveUsr;
            $('freezeBadge').classList.toggle('hidden', !$('freezeVars').checked);
            const onlyLocked = $('lockedOnly').checked;
            const items = state.vars.map((v, i) => ({ v, i })).filter(x => !onlyLocked || x.v.locked);
            if (!items.length) {
                const empty = document.createElement('div');
                empty.className = 'status';
                empty.textContent = onlyLocked ? 'No locked variables yet — click lock below.' : 'No variables defined yet.';
                box.appendChild(empty);
                return;
            }
            for (const { v, i } of items) {
                const card = document.createElement('div');
                card.className = 'lv-card' + (v.locked ? ' locked' : '');
                const nm = document.createElement('span');
                nm.className = 'lv-name';
                nm.textContent = `${v.locked ? '🔒 ' : ''}${v.name || `r${i}`} (R${i})`;
                const val = document.createElement('span');
                val.className = 'lv-val';
                val.textContent = src[i] != null ? Number(src[i]).toFixed(0) : (v.init || '0');
                card.append(nm, val);
                box.appendChild(card);

                const rowLive = $(`vl_${i}`);
                if (rowLive) rowLive.textContent = src[i] != null ? Number(src[i]).toFixed(0) : '—';
            }
        }

        function renderVars() {
            const g = $('varsGrid');
            g.innerHTML = '';
            state.vars.forEach((v, i) => {
                const row = document.createElement('div');
                row.className = 'var-row' + (v.locked ? ' locked' : '');

                const tag = document.createElement('span');
                tag.textContent = `R${i}`;
                tag.style.color = 'var(--muted)';

                const nm = document.createElement('input');
                nm.type = 'text'; nm.value = v.name; nm.placeholder = 'name'; nm.disabled = !!v.locked;
                nm.oninput = () => {
                    v.name = nm.value.replace(/[^a-zA-Z0-9_]/g, '');
                    renderLiveVars();
                    refreshPreview();
                };

                const ini = document.createElement('input');
                ini.type = 'text'; ini.value = '0'; ini.disabled = true;
                ini.title = 'Starts at 0. Use SET in LAYOUT ON_ENTER to change it.';
                ini.oninput = () => { v.init = ini.value; renderLiveVars(); refreshPreview(); };

                const lv = document.createElement('span');
                lv.className = 'var-live'; lv.id = `vl_${i}`;

                const lk = document.createElement('button');
                lk.textContent = v.locked ? '🔒' : '🔓';
                lk.className = v.locked ? 'lock-on' : '';
                lk.title = v.locked ? 'Unlock editing & unpin' : 'Lock editing & pin to Live Preview';
                lk.onclick = () => { v.locked = !v.locked; renderVars(); };

                const del = document.createElement('button');
                del.textContent = '×'; del.title = 'Remove'; del.disabled = !!v.locked;
                del.onclick = () => { state.vars.splice(i, 1); renderVars(); refreshPreview(); };

                row.append(tag, nm, ini, lv, lk, del);
                g.appendChild(row);
            });
            $('addVarBtn').disabled = state.vars.length >= MAX_VARS;
            renderLiveVars();
        }

        function renderHelpCats() {
            const box = $('helpCats');
            box.innerHTML = '';
            for (const c of HELP_CATS) {
                const b = document.createElement('button');
                b.className = 'pill' + (c === helpCat ? ' active' : '');
                b.textContent = c;
                b.onclick = () => { helpCat = c; renderHelpCats(); renderHelpList(); };
                box.appendChild(b);
            }
        }

        function renderHelpList() {
            const list = $('helpList');
            list.innerHTML = '';
            const q = $('helpFilter').value.trim().toLowerCase();
            const hits = KW_HELP.filter(k =>
                (helpCat === 'All' || k.c === helpCat) &&
                (!q || k.s.toLowerCase().includes(q) || k.d.toLowerCase().includes(q) || k.c.toLowerCase().includes(q))
            );
            if (!hits.length) {
                const d = document.createElement('div');
                d.className = 'status';
                d.textContent = 'No matching keywords.';
                list.appendChild(d);
                return;
            }
            for (const k of hits) {
                const btn = document.createElement('button');
                btn.type = 'button';
                btn.className = 'help-item';
                const syn = document.createElement('span');
                syn.className = 'help-syn';
                renderSyntax(syn, k.s);
                const desc = document.createElement('span');
                desc.className = 'help-desc';
                desc.textContent = k.d;
                btn.append(syn, desc);
                btn.onclick = () => insertKeyword(k.s, !!k.inl);
                list.appendChild(btn);
            }
        }

        function refreshPreview() {
            if ($('previewDet').open) $('txtPreview').textContent = serializeObj(state);
        }

        function renderAll() {
            $('layoutName').value = state.name;
            $('layoutRgb').value = rgbToHex(state.rgb);
            if ($('blobHex')) $('blobHex').value = state.blobHex || '';
            updateBlobCount();
            if (!state.layers.includes(curLayer)) curLayer = 'base';
            renderSlots(); renderLayers(); renderTrigs(); renderHooks(); renderHookMatrix(); loadEditor(); renderVars();
        }

        // Inline add helpers
        function bindInline(rowId, inpId, okId, cancelId, onConfirm) {
            const row = $(rowId), inp = $(inpId);
            const close = () => { row.classList.add('hidden'); inp.value = ''; };
            const submit = () => { if (onConfirm(inp.value.trim()) !== false) close(); else inp.focus(); };
            $(okId).onclick = submit;
            $(cancelId).onclick = close;
            inp.onkeydown = e => {
                if (e.key === 'Enter') { e.preventDefault(); submit(); }
                else if (e.key === 'Escape') close();
            };
            return (preset = '') => { row.classList.remove('hidden'); inp.value = preset; inp.focus(); };
        }

        const openNewPeriodic = (() => {
            const row = $('newPeriodicRow'), nmInp = $('newPeriodicName'), msInp = $('newPeriodicMs');
            const close = () => { row.classList.add('hidden'); nmInp.value = ''; msInp.value = '20'; };
            const submit = () => {
                const nm = nmInp.value.trim();
                const ms = Math.max(1, Math.min(60000, parseInt(msInp.value, 10) || 20));
                if (!nm || !validName(nm)) { setStatus('Periodic name: letters, digits, _ (start with letter/_).', 'err'); nmInp.focus(); return; }
                saveEditorToState();
                const key = `${curLayer}:LAYOUT:PERIODIC:${nm}`;
                if (!(key in state.blocks)) state.blocks[key] = '';
                state.params[key] = ms;
                curTrig = 'LAYOUT';
                curHook = `PERIODIC:${nm}`;
                renderLayers(); renderTrigs(); renderHooks(); renderHookMatrix(); loadEditor();
                $('codeBox').focus();
                setStatus(`Added periodic "${nm}" (${ms}ms) on ${curLayer}.`, 'ok');
                close();
            };
            $('newPeriodicOk').onclick = submit;
            $('newPeriodicCancel').onclick = close;
            for (const inp of [nmInp, msInp]) {
                inp.onkeydown = e => {
                    if (e.key === 'Enter') { e.preventDefault(); submit(); }
                    else if (e.key === 'Escape') close();
                };
            }
            return () => {
                $('newPeriodicLayer').textContent = curLayer;
                row.classList.remove('hidden');
                nmInp.focus();
            };
        })();

        const openNewShift = bindInline('newShiftRow', 'newShiftName', 'newShiftOk', 'newShiftCancel', nm => {
            if (!nm || !validName(nm) || RESERVED_LAYERS.includes(nm.toLowerCase())) {
                setStatus('Shift name: letters, digits, _ (not base/LAYOUT).', 'err'); return false;
            }
            if (state.layers.includes(nm)) { setStatus(`Shift "${nm}" already exists.`, 'err'); return false; }
            if (state.layers.length >= MAX_LAYERS) { setStatus(`Max ${MAX_SHIFTS} shift layers (L1..L${MAX_SHIFTS}).`, 'err'); return false; }
            saveEditorToState();
            state.layers.push(nm);
            curLayer = nm;
            renderLayers(); renderHooks(); renderHookMatrix(); loadEditor(); refreshPreview();
            setStatus(`Added shift layer "${nm}".`, 'ok');
        });

        // Wire controls
        $('slotSel').onchange = () => {
            saveEditorToState();
            curSlot = parseInt($('slotSel').value, 10) || 0;
            const cur = catalog[curSlot];
            if (localCache[curSlot]) {
                state = parseLayout(localCache[curSlot]);
            } else {
                state = mkEmpty(curSlot, (cur && cur.used) ? cur.name : `LAYOUT_${curSlot}`);
                if (cur && cur.rgb) state.rgb = [...cur.rgb];
            }
            curLayer = 'base'; curTrig = 'BTN_1'; curHook = 'ON_PRESS';
            renderAll();
            setStatus(`Selected slot ${curSlot}.`);
            if (!localCache[curSlot]) loadSource(curSlot);
        };
        $('layoutName').oninput = () => { state.name = $('layoutName').value; refreshPreview(); };
        $('layoutRgb').oninput = () => { state.rgb = hexToRgb($('layoutRgb').value); refreshPreview(); };
        $('suppressChk').onchange = () => { saveEditorToState(); refreshPreview(); };
        $('codeBox').oninput = () => { saveEditorToState(); refreshPreview(); };
        $('blobHex').oninput = () => {
            state.blobHex = $('blobHex').value;
            localCache[curSlot] = serializeObj(state);
            updateBlobCount();
            refreshPreview();
        };
        $('paramMs').oninput = () => {
            saveEditorToState();
            if (isPeriodicSel()) renderHookMatrix();
            refreshPreview();
        };
        $('previewDet').ontoggle = refreshPreview;

        $('addPeriodicBtn').onclick = () => openNewPeriodic();
        $('addShiftBtn').onclick = () => openNewShift('');
        $('clearHookLogBtn').onclick = () => { hookLog.length = 0; $('hookLog').textContent = '(cleared)'; };

        $('trigSel').onchange = () => {
            const prev = curTrig, v = $('trigSel').value;
            saveEditorToState();
            curTrig = v;
            renderLayers(); renderTrigs(); renderHooks(); loadEditor();
        };
        $('hookSel').onchange = () => {
            const prev = curHook, v = $('hookSel').value;
            if (v === '__NEW_PERIODIC__') { $('hookSel').value = prev; openNewPeriodic(); return; }
            saveEditorToState();
            curHook = v;
            renderHooks(); loadEditor();
        };
        $('delBlockBtn').onclick = () => {
            if (isPeriodicSel()) {
                const nm = curHook.slice(9);
                const k = blockKey(curLayer, curTrig, curHook);
                delete state.blocks[k];
                delete state.params[k];
                curHook = 'ON_ENTER';
                renderHooks(); renderHookMatrix(); loadEditor();
                setStatus(`Deleted periodic "${nm}" from ${curLayer}.`);
            } else {
                $('codeBox').value = '';
                saveEditorToState();
                refreshPreview();
            }
        };
        $('helpBtn').onclick = () => {
            const open = $('helpBox').classList.toggle('hidden') === false;
            if (open) $('helpFilter').focus();
        };
        $('helpFilter').oninput = renderHelpList;
        $('freezeVars').onchange = () => { if ($('freezeVars').checked) frozenUsr = [...liveUsr]; renderLiveVars(); };
        $('lockedOnly').onchange = renderLiveVars;
        $('addVarBtn').onclick = () => {
            if (state.vars.length >= MAX_VARS) return;
            state.vars.push({ name: `var_${state.vars.length}`, init: '0', locked: false });
            renderVars(); refreshPreview();
        };
        $('showPhys').onchange = () => $('physPanel').classList.toggle('hidden', !$('showPhys').checked);

        $('dlBtn').onclick = () => {
            saveEditorToState();
            const blob = new Blob([serializeObj(state)], { type: 'text/plain' });
            const a = document.createElement('a');
            a.href = URL.createObjectURL(blob);
            a.download = `${String(curSlot).padStart(2, '0')}.txt`;
            a.click();
            URL.revokeObjectURL(a.href);
        };
        $('upBtn').onclick = () => $('fileInp').click();
        $('fileInp').onchange = async () => {
            const f = $('fileInp').files[0];
            if (!f) return;
            state = parseLayout(await f.text());
            localCache[curSlot] = serializeObj(state);
            curLayer = 'base'; curTrig = 'BTN_1'; curHook = 'ON_PRESS';
            renderAll();
            if (state._droppedLayers && state._droppedLayers.length) {
                setStatus(`Loaded ${f.name} into slot ${curSlot} — WARNING: skipped shifts over v4 limit (${MAX_SHIFTS} max): ${state._droppedLayers.join(', ')}`, 'err');
            } else {
                setStatus(`Loaded ${f.name} into slot ${curSlot}.`, 'ok');
            }
            $('fileInp').value = '';
        };

        // Dongle API helpers
        async function postAct(url, okMsg) {
            if (IS_FILE) { setStatus('Offline — open from Dongle AP.', 'err'); return null; }
            try {
                const r = await fetch(url, { method: 'POST' });
                const j = await r.json().catch(() => ({}));
                if (!r.ok || j.ok === false) throw new Error(j.error || ('HTTP ' + r.status));
                setStatus(okMsg, 'ok');
                return j;
            } catch (e) { setStatus(e.message, 'err'); return null; }
        }

        async function postMode() {
            const hid = $('liveHid').checked ? 1 : 0;
            const phys = $('livePhys').checked ? 1 : 0;
            $('hidMode').textContent = hid ? 'LIVE' : 'dry-run';
            $('physMode').textContent = phys ? 'LIVE' : 'dry-run';
            if (IS_FILE) return;
            try { await fetch(`/api/mode?live_hid=${hid}&live_phys=${phys}`, { method: 'POST' }); } catch { }
        }
        $('liveHid').onchange = postMode;
        $('livePhys').onchange = postMode;

        $('defBtn').onclick = () => postAct('/api/default', 'Loaded DEFAULT starter layout in RAM.');
        $('clrBtn').onclick = () => {
            if (confirm(`Clear slot ${curSlot} from LittleFS?`)) {
                postAct(`/api/clear?slot=${curSlot}`, `Slot ${curSlot} cleared.`).then(fetchCatalog);
            }
        };
        $('calBtn').onclick = () => {
            if (confirm('Start resistor ladder calibration on the HMI?')) {
                postAct('/api/calibrate', 'Calibration command sent to HMI.');
            }
        };
        $('exitBtn').onclick = () => postAct('/api/exit', 'Exiting Config Mode...');

        // v4 binary format constants & helpers (matching Dongle LayoutFormat.h, 4744 B)
        const LAYOUT_SIZE = 4744, MAX_HOOKS = 64, MAX_STEPS = 256, MAX_BLOB = 1024, MAX_REGS = 16;

        const BTN_MAP = { SPDT: 0, SW4: 1, BTN_4: 1, SW3: 2, BTN_3: 2, SW2: 3, BTN_2: 3, SW1: 4, BTN_1: 4, ENC_SW: 6, ENC2_SW: 6, JOY_SW: 7 };
        const TRIG_ID = { PRESS: 0, RELEASE: 1, PERIODIC: 2, HOLD: 3, ENC_CW: 4, ENC_CCW: 5, ENC_CHANGE: 6, JOY_CHANGE: 7, PAD_CHANGE: 8, PAD_TAP: 9, PAD_TAP_2: 10, LAYER_ENTER: 11, LAYER_EXIT: 12 };
        const OP = {
            NOP: 0, WAIT_MS: 1, SKIP: 2, SKIP_IF_NOT: 3, STOP_HOOK: 4,
            LAYER_SET: 5, LAYER_CLEAR: 6, LAYER_TOGGLE: 7,
            HID_KEY_DOWN: 8, HID_KEY_UP: 9, HID_KEY_TAP: 10,
            I2C_WRITE: 11, I2C_WRITE_REG: 12, UART_WRITE: 13, REG_LOG: 14,
            GPIO_MODE: 15, GPIO_SET: 16, GPIO_READ: 17, I2C_READ_REG: 18, UART_READ_BYTE: 19,
            REG_SET: 20, REG_AND: 21, REG_OR: 22, REG_XOR: 23, REG_SHL: 24, REG_SHR: 25,
            HID_MOUSE_MOVE: 26, HID_MOUSE_SCROLL: 27, HID_MOUSE_DOWN: 28, HID_MOUSE_UP: 29, HID_MOUSE_CLICK: 30, HID_MEDIA: 31,
            HMI_LED: 32, HMI_BEEP: 33,
            REG_ADD: 34, REG_SUB: 35, REG_MUL: 36, REG_DIV: 37, REG_MOD: 38,
            REG_CLAMP: 39, REG_READ_INPUT: 40
        };
        const CMP = { EQ: 0, NE: 1, GT: 2, LT: 3, GTE: 4, LTE: 5, BIT_SET: 6, BIT_CLR: 7, '==': 0, '!=': 1, '>': 2, '<': 3, '>=': 4, '<=': 5 };
        const IN_SRC = { JOY_X: 0, JOY_Y: 1, ENC_D: 3, PAD_CNT: 4, PAD_X: 5, PAD_Y: 6, PAD_DX: 7, PAD_DY: 8, BTN_MASK: 9 };
        const MOUSE_BTN = { LEFT: 1, RIGHT: 2, MIDDLE: 4 };
        const MODS = { LCTRL: 0x01, LSHIFT: 0x02, LALT: 0x04, LGUI: 0x08, RCTRL: 0x10, RSHIFT: 0x20, RALT: 0x40, RGUI: 0x80 };
        const KEYS = {
            A: 0x04, B: 0x05, C: 0x06, D: 0x07, E: 0x08, F: 0x09, G: 0x0A, H: 0x0B, I: 0x0C, J: 0x0D, K: 0x0E, L: 0x0F, M: 0x10,
            N: 0x11, O: 0x12, P: 0x13, Q: 0x14, R: 0x15, S: 0x16, T: 0x17, U: 0x18, V: 0x19, W: 0x1A, X: 0x1B, Y: 0x1C, Z: 0x1D,
            '1': 0x1E, '2': 0x1F, '3': 0x20, '4': 0x21, '5': 0x22, '6': 0x23, '7': 0x24, '8': 0x25, '9': 0x26, '0': 0x27,
            ENTER: 0x28, ESC: 0x29, BKSP: 0x2A, BACKSPACE: 0x2A, TAB: 0x2B, SPACE: 0x2C,
            F1: 0x3A, F2: 0x3B, F3: 0x3C, F4: 0x3D, F5: 0x3E, F6: 0x3F, F7: 0x40, F8: 0x41, F9: 0x42, F10: 0x43, F11: 0x44, F12: 0x45,
            DELETE: 0x4C, RIGHT: 0x4F, LEFT: 0x50, DOWN: 0x51, UP: 0x52
        };
        const MEDIA = { PLAY_PAUSE: 0x00CD, NEXT: 0x00B5, PREV: 0x00B6, STOP: 0x00B7, MUTE: 0x00E2, VOL_UP: 0x00E9, VOL_DOWN: 0x00EA };

        const parseNum = s => { s = String(s).trim(); return (s.startsWith('0x') || s.startsWith('0X')) ? parseInt(s, 16) : (parseInt(s, 10) || 0); };

        function parseKeyCombo(tok) {
            let mods = 0, usage = 0;
            for (const p of String(tok).toUpperCase().split('+').filter(Boolean)) {
                if (MODS[p]) mods |= MODS[p];
                else if (KEYS[p] != null) usage = KEYS[p];
                else if (p.startsWith('0X')) usage = parseInt(p, 16) & 0xFF;
            }
            return (mods << 8) | (usage & 0xFF);
        }

        function getVarIdx(name) {
            if (name == null) return -1;
            if (/^R(\d+)$/i.test(name)) { const n = parseInt(name.slice(1), 10); if (n < MAX_REGS) return n; }
            const i = state.vars.findIndex(v => v.name.toUpperCase() === String(name).toUpperCase());
            return i >= 0 ? i : -1;
        }

        function getLayerIdx(name) {
            if (/^L([0-7])$/i.test(name)) return parseInt(name.slice(1), 10);
            if (String(name).toLowerCase() === 'base') return 0;
            return state.layers.findIndex(l => l.toLowerCase() === String(name).toLowerCase());
        }

        function parseBlob() {
            const raw = ($('blobHex') ? $('blobHex').value : (state.blobHex || '')).trim();
            if (!raw) return new Uint8Array(0);
            const toks = raw.split(/[\s,]+/).filter(Boolean);
            if (toks.length > MAX_BLOB) throw new Error(`Blob > ${MAX_BLOB} B`);
            return new Uint8Array(toks.map(t => {
                const clean = t.replace(/^0x/i, '');
                if (!/^[0-9a-fA-F]{1,2}$/.test(clean)) throw new Error('Bad hex: ' + t);
                return parseInt(clean, 16);
            }));
        }

        function updateBlobCount() {
            const el = $('blobLen');
            if (!el) return;
            try {
                const n = parseBlob().length;
                el.textContent = `${n} / ${MAX_BLOB} B`;
                el.className = '';
            } catch (e) {
                el.textContent = e.message;
                el.className = 'status err';
            }
        }

        const TRIG_ALIAS = { SW1: 'BTN_1', SW2: 'BTN_2', SW3: 'BTN_3', SW4: 'BTN_4', ENC2: 'ENC', ENC2_SW: 'ENC_SW' };
        const normTrigName = s => { const u = String(s || '').toUpperCase(); return TRIG_ALIAS[u] || u; };

        function parseSuppressDirective(mode, args, rawLine) {
            if (!args.length) {
                throw new Error(`${mode} needs a target (e.g. ${mode} PERIODIC update_led or ${mode} BTN_1 ON_PRESS)`);
            }
            let layIdx = null;
            let rest = args;
            const a0 = args[0];
            const a0Up = a0.toUpperCase();
            if (args.length >= 2 && a0Up !== 'PERIODIC' && !a0Up.startsWith('PERIODIC:')) {
                const asTrig = normTrigName(a0Up);
                if (!HOOKS[asTrig]) {
                    const li = getLayerIdx(a0);
                    if (li >= 0 && li < MAX_LAYERS) {
                        layIdx = li;
                        rest = args.slice(1);
                    }
                }
            }
            if (!rest.length) {
                throw new Error(`${mode} missing trigger/PERIODIC after layer "${a0}"`);
            }
            const r0Up = rest[0].toUpperCase();
            if (r0Up === 'PERIODIC') {
                if (!rest[1]) throw new Error(`${mode} PERIODIC needs a name (use "*" for all periodics)`);
                return { _sup: true, mode, layIdx, trig: 'LAYOUT', hook: 'PERIODIC', periodicName: rest[1] === '*' ? null : rest[1], raw: rawLine };
            }
            if (r0Up.startsWith('PERIODIC:')) {
                const pName = rest[0].slice(9);
                if (!pName) throw new Error(`${mode} PERIODIC needs a name`);
                return { _sup: true, mode, layIdx, trig: 'LAYOUT', hook: 'PERIODIC', periodicName: pName === '*' ? null : pName, raw: rawLine };
            }
            const trig = normTrigName(r0Up);
            if (!HOOKS[trig]) throw new Error(`Unknown ${mode} trigger: ${rest[0]}`);
            if (rest.length === 1) {
                return { _sup: true, mode, layIdx, trig, hook: null, periodicName: null, raw: rawLine };
            }
            const r1Up = rest[1].toUpperCase();
            if (r1Up === 'PERIODIC') {
                if (trig !== 'LAYOUT') throw new Error(`${mode} ${trig} does not support PERIODIC`);
                const pName = rest[2] && rest[2] !== '*' ? rest[2] : null;
                return { _sup: true, mode, layIdx, trig: 'LAYOUT', hook: 'PERIODIC', periodicName: pName, raw: rawLine };
            }
            if (r1Up.startsWith('PERIODIC:')) {
                if (trig !== 'LAYOUT') throw new Error(`${mode} ${trig} does not support PERIODIC`);
                const pName = rest[1].slice(9);
                return { _sup: true, mode, layIdx, trig: 'LAYOUT', hook: 'PERIODIC', periodicName: (!pName || pName === '*') ? null : pName, raw: rawLine };
            }
            if (!HOOKS[trig].includes(r1Up)) {
                throw new Error(`Unknown hook "${rest[1]}" for ${trig}`);
            }
            return { _sup: true, mode, layIdx, trig, hook: r1Up, periodicName: null, raw: rawLine };
        }

        function matchSuppressTargets(dir, entries) {
            const hits = [];
            for (let i = 0; i < entries.length; i++) {
                const e = entries[i];
                if (dir.layIdx != null && e.layIdx !== dir.layIdx) continue;
                if (e.trigNorm !== dir.trig) continue;
                if (dir.hook != null && e.hkName !== dir.hook) continue;
                if (dir.periodicName != null && e.periodicName.toLowerCase() !== dir.periodicName.toLowerCase()) continue;
                hits.push(i);
            }
            return hits;
        }

        function compileSteps(rawText, usedRegs = null) {
            const vIdx = name => {
                const idx = getVarIdx(name);
                if (idx >= 0 && usedRegs) usedRegs.add(idx);
                return idx;
            };
            const isNumTok = tok => tok != null && /^(0x[0-9a-fA-F]+|-?\d+)$/.test(String(tok).trim());
            const parseImm = (tok, ctx) => {
                if (!isNumTok(tok)) throw new Error(`${ctx}: expected integer literal, got "${tok ?? ''}"`);
                return parseNum(tok);
            };
            const findInSrc = (...toks) => toks.find(x => x != null && IN_SRC[String(x).toUpperCase()] != null);
            const lines = rawText.split(/\r?\n/).map(l => l.split('#')[0].trim()).filter(Boolean);
            const expand = list => {                    // unrolls REPEAT blocks
                const out = [];
                for (let i = 0; i < list.length; i++) {
                    const m = list[i].match(/^REPEAT\s+(\d+)$/i);
                    if (!m) { out.push(list[i]); continue; }
                    let depth = 1, j = i + 1;
                    for (; j < list.length; j++) {
                        if (/^(IF|REPEAT)\b/i.test(list[j])) depth++;
                        else if (/^END$/i.test(list[j]) && --depth === 0) break;
                    }
                    if (depth) throw new Error('REPEAT without END');
                    const body = expand(list.slice(i + 1, j));
                    for (let k = 0; k < Math.min(64, +m[1] || 1); k++) out.push(...body);
                    i = j;
                }
                return out;
            };
            const flat = expand(lines);
            let openIfs = 0;
            const steps = [];
            for (const line of flat) {
                const t = line.split(/[\s,=]+/).filter(Boolean);
                const cmd = t[0].toUpperCase();
                const s = (op, flags = 0, a = 0, b = 0, c = 0, val = 0) => steps.push({ op, flags, a, b, c, val });
                if (cmd === 'NOP') s(OP.NOP);
                else if (cmd === 'SUPPRESS' || cmd === 'UNSUPPRESS') {
                    steps.push(parseSuppressDirective(cmd, t.slice(1), line));
                }
                else if (cmd === 'DELAY' || cmd === 'WAIT' || cmd === 'SLEEP' || cmd === 'WAIT_MS') s(OP.WAIT_MS, 0, 0, 0, 0, parseImm(t[1], cmd));
                else if (cmd === 'IF') {
                    const m = line.match(/^IF\s+(\w+)\s*(==|!=|>=|<=|>|<|EQ|NE|GTE|LTE|GT|LT|BIT_SET|BIT_CLR)\s*(\S+)$/i);
                    if (!m) throw new Error('Use: IF <var> <cmp> <number>');
                    const r = vIdx(m[1]); if (r < 0) throw new Error('Unknown var: ' + m[1]);
                    s(OP.SKIP_IF_NOT, CMP[m[2].toUpperCase()], r, 0, 0, parseImm(m[3], 'IF'));
                    steps[steps.length - 1]._if = true;
                    openIfs++;
                }
                else if (cmd === 'END') {
                    if (--openIfs < 0) throw new Error('END without IF');
                    steps.push({ _end: true });
                }
                else if (cmd === 'STOP_HOOK') {
                    if ((t[1] || '').toUpperCase() === 'MATCH_PRESS') s(OP.STOP_HOOK, 1, 0);
                    else s(OP.STOP_HOOK, 0, parseNum(t[1]));
                }
                else if (cmd === 'SHIFT_ON' || cmd === 'LAYER_SET') { const l = getLayerIdx(t[1] || ''); if (l < 1 || l > MAX_SHIFTS) throw new Error('Bad shift: ' + t[1]); s(OP.LAYER_SET, 0, l); }
                else if (cmd === 'SHIFT_OFF' || cmd === 'LAYER_CLEAR') { const l = getLayerIdx(t[1] || ''); if (l < 1 || l > MAX_SHIFTS) throw new Error('Bad shift: ' + t[1]); s(OP.LAYER_CLEAR, 0, l); }
                else if (cmd === 'SHIFT_TOGGLE' || cmd === 'LAYER_TOGGLE') { const l = getLayerIdx(t[1] || ''); if (l < 1 || l > MAX_SHIFTS) throw new Error('Bad shift: ' + t[1]); s(OP.LAYER_TOGGLE, 0, l); }
                else if (cmd === 'KEY_DOWN' || cmd === 'HID_KEY_DOWN') s(OP.HID_KEY_DOWN, 0, parseKeyCombo(t.slice(1).join('+')));
                else if (cmd === 'KEY_UP' || cmd === 'HID_KEY_UP') s(OP.HID_KEY_UP, 0, parseKeyCombo(t.slice(1).join('+')));
                else if (cmd === 'KEY_TAP' || cmd === 'HID_KEY_TAP') s(OP.HID_KEY_TAP, 0, parseKeyCombo(t.slice(1).join('+')));
                else if (cmd === 'MOUSE_MOVE' || cmd === 'HID_MOUSE_MOVE') {
                    if (t[1] == null || t[2] == null) throw new Error('MOUSE_MOVE needs <dx> <dy>');
                    const rx = vIdx(t[1]), ry = vIdx(t[2]);
                    if (rx >= 0 && ry >= 0) s(OP.HID_MOUSE_MOVE, 1, 0, rx, ry);
                    else if (isNumTok(t[1]) && isNumTok(t[2])) s(OP.HID_MOUSE_MOVE, 0, 0, parseNum(t[1]) & 0xFFFF, parseNum(t[2]) & 0xFFFF);
                    else {
                        const srcHit = findInSrc(t[1], t[2]);
                        if (srcHit) throw new Error(`MOUSE_MOVE takes vars or integers, not input source "${srcHit}" — use READ_INPUT <var> ${String(srcHit).toUpperCase()} first`);
                        throw new Error('MOUSE_MOVE requires both args to be vars or both integers (do not mix)');
                    }
                }
                else if (cmd === 'MOUSE_SCROLL' || cmd === 'HID_MOUSE_SCROLL') {
                    if (t[1] == null) throw new Error('MOUSE_SCROLL needs <w> [hw]');
                    const rw = vIdx(t[1]), hasH = t[2] != null, rh = hasH ? vIdx(t[2]) : -1;
                    if (rw >= 0 && (!hasH || rh >= 0)) s(OP.HID_MOUSE_SCROLL, 1, 0, rw, rh >= 0 ? rh : 0);
                    else if (isNumTok(t[1]) && (!hasH || isNumTok(t[2]))) s(OP.HID_MOUSE_SCROLL, 0, 0, parseNum(t[1]) & 0xFFFF, (hasH ? parseNum(t[2]) : 0) & 0xFFFF);
                    else {
                        const srcHit = findInSrc(t[1], t[2]);
                        if (srcHit) throw new Error(`MOUSE_SCROLL takes vars or integers, not input source "${srcHit}" — use READ_INPUT <var> ${String(srcHit).toUpperCase()} first`);
                        throw new Error('MOUSE_SCROLL requires vars or integers (do not mix)');
                    }
                }
                else if (cmd === 'MOUSE_DOWN' || cmd === 'HID_MOUSE_DOWN') s(OP.HID_MOUSE_DOWN, 0, MOUSE_BTN[(t[1] || '').toUpperCase()] || parseNum(t[1]));
                else if (cmd === 'MOUSE_UP' || cmd === 'HID_MOUSE_UP') s(OP.HID_MOUSE_UP, 0, MOUSE_BTN[(t[1] || '').toUpperCase()] || parseNum(t[1]));
                else if (cmd === 'MOUSE_CLICK' || cmd === 'HID_MOUSE_CLICK') s(OP.HID_MOUSE_CLICK, 0, MOUSE_BTN[(t[1] || '').toUpperCase()] || parseNum(t[1]));
                else if (cmd === 'MEDIA' || cmd === 'HID_MEDIA') s(OP.HID_MEDIA, 0, MEDIA[(t[1] || '').toUpperCase()] || parseNum(t[1]));
                else if (cmd === 'LED') {
                    if (t[1] == null || t[2] == null || t[3] == null) throw new Error('LED needs <r> <g> <b>');
                    const rr = vIdx(t[1]), rg = vIdx(t[2]), rb = vIdx(t[3]);
                    if (rr >= 0 && rg >= 0 && rb >= 0) s(OP.HMI_LED, 2, (1 << 8) | rr, rg, rb);
                    else if (isNumTok(t[1]) && isNumTok(t[2]) && isNumTok(t[3])) {
                        const r = parseNum(t[1]), g = parseNum(t[2]), b = parseNum(t[3]);
                        if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) {
                            throw new Error(`LED RGB literals must be 0..255 (got ${r}, ${g}, ${b})`);
                        }
                        s(OP.HMI_LED, 2, r & 0xFF, g & 0xFF, b & 0xFF);
                    } else {
                        throw new Error('LED requires all 3 args to be vars (e.g. LED RED ZERO BLUE) or all 3 integers 0..255 — do not mix');
                    }
                }
                else if (cmd === 'BEEP' || cmd === 'HMI_BEEP') {
                    if (t[1] == null) throw new Error('BEEP needs <freqHz> [ms]');
                    const freq = parseImm(t[1], 'BEEP <freqHz>');
                    const dur = t[2] != null ? parseImm(t[2], 'BEEP <ms>') : 50;
                    s(OP.HMI_BEEP, 0, freq & 0xFFFF, 0, 0, dur);
                }
                else if (cmd === 'SET' || cmd === 'REG_SET') {
                    const dst = vIdx(t[1]); if (dst < 0) throw new Error('Unknown var: ' + t[1]);
                    const src = vIdx(t[2]);
                    if (src >= 0) s(OP.REG_SET, 1, dst, src);
                    else {
                        const srcHit = findInSrc(t[2]);
                        if (srcHit) throw new Error(`SET takes a var or integer, not input source "${srcHit}" — use READ_INPUT ${t[1]} ${String(srcHit).toUpperCase()}`);
                        s(OP.REG_SET, 0, dst, 0, 0, parseImm(t[2], 'SET'));
                    }
                }
                else if (cmd === 'CALC') {
                    const dst = vIdx(t[1]); if (dst < 0) throw new Error('Unknown var: ' + t[1]);
                    const lhs = vIdx(t[2]); if (lhs !== dst) throw new Error('CALC must be in-place: CALC <var> = <var> <op> <val|var>');
                    const opMap = { '+': OP.REG_ADD, '-': OP.REG_SUB, '*': OP.REG_MUL, '/': OP.REG_DIV, '%': OP.REG_MOD, '&': OP.REG_AND, '|': OP.REG_OR, '^': OP.REG_XOR, '<<': OP.REG_SHL, '>>': OP.REG_SHR };
                    const alu = opMap[t[3]]; if (alu == null) throw new Error('Bad CALC op: ' + t[3]);
                    const rhsIdx = vIdx(t[4]);
                    if (rhsIdx >= 0) s(alu, 1, dst, rhsIdx);
                    else s(alu, 0, dst, 0, 0, parseImm(t[4], 'CALC'));
                }
                else if (cmd === 'MAP') {
                // MAP dst = src inLo inHi outLo outHi
                const dst = vIdx(t[1]), src = vIdx(t[2]);
                if (dst < 0 || src < 0) throw new Error('MAP: unknown var');
                const [inLo, inHi, outLo, outHi] = [3, 4, 5, 6].map(i => parseImm(t[i], 'MAP range'));
                if (inLo === inHi) throw new Error('MAP: source range is empty');

                s(OP.REG_SET, 1, dst, src);                        // dst = src
                s(OP.REG_SUB, 0, dst, 0, 0, inLo);                 // dst -= inLo
                s(OP.REG_MUL, 0, dst, 0, 0, outHi - outLo);        // dst *= output span
                s(OP.REG_DIV, 0, dst, 0, 0, inHi - inLo);          // dst /= input span
                s(OP.REG_ADD, 0, dst, 0, 0, outLo);                // dst += outLo
            }
                else if (cmd === 'CLAMP' || cmd === 'REG_CLAMP') {
                    const dst = vIdx(t[1]); if (dst < 0) throw new Error('Unknown var: ' + t[1]);
                    const lo = parseImm(t[2], 'CLAMP <min>');
                    const hi = parseImm(t[3], 'CLAMP <max>');
                    s(OP.REG_CLAMP, 0, dst, lo & 0xFFFF, hi & 0xFFFF);
                }
                else if (cmd === 'READ_INPUT' || cmd === 'REG_READ_INPUT') {
                    const dst = vIdx(t[1]); if (dst < 0) throw new Error('Unknown var: ' + t[1]);
                    const src = IN_SRC[(t[2] || '').toUpperCase()]; if (src == null) throw new Error('Bad input src: ' + t[2]);
                    s(OP.REG_READ_INPUT, 0, dst, src);
                }
                else if (cmd === 'GPIO_MODE') s(OP.GPIO_MODE, 0, parseNum(t[1]), 0, 0, parseNum(t[2]));
                else if (cmd === 'GPIO_SET') s(OP.GPIO_SET, 0, parseNum(t[1]), 0, 0, parseNum(t[2]));
                else if (cmd === 'GPIO_READ') { const r = vIdx(t[2]); if (r < 0) throw new Error('Unknown var: ' + t[2]); s(OP.GPIO_READ, 0, parseNum(t[1]), r); }
                else if (cmd === 'I2C_READ_REG') {
                    const r = vIdx(t[3]); if (r < 0) throw new Error('Unknown var: ' + t[3]);
                    const up = t.slice(5).map(x => x.toUpperCase());
                    const fl = (up.includes('USE_REG') ? 1 : 0) | (up.includes('BE') ? 2 : 0) | (up.includes('SEXT') ? 4 : 0);
                    s(OP.I2C_READ_REG, fl, parseNum(t[1]) & 0x7F, parseNum(t[2]) & 0xFF, r, parseNum(t[4] || 1));
                }
                else if (cmd === 'I2C_WRITE_REG') {
                    const r = vIdx(t[3]); if (r < 0) throw new Error('Unknown var: ' + t[3]);
                    const be = t.slice(5).some(x => x.toUpperCase() === 'BE');
                    const len = Math.max(1, Math.min(4, parseNum(t[4] || 1)));
                    s(OP.I2C_WRITE_REG, (len << 4) | (be ? 2 : 0), parseNum(t[1]) & 0x7F, parseNum(t[2]) & 0xFF, r);
                }
                else if (cmd === 'I2C_WRITE') s(OP.I2C_WRITE, 0, parseNum(t[1]) & 0x7F, parseNum(t[2]), parseNum(t[3]));
                else if (cmd === 'UART_WRITE') s(OP.UART_WRITE, parseNum(t[1]) & 1, 0, parseNum(t[2]), parseNum(t[3]));
                else if (cmd === 'UART_READ_BYTE') { const r = vIdx(t[2]); if (r < 0) throw new Error('Unknown var: ' + t[2]); s(OP.UART_READ_BYTE, parseNum(t[1]) & 1, 0, r); }
                else if (cmd === 'REG_LOG') { const r = vIdx(t[2]); if (r < 0) throw new Error('Unknown var: ' + t[2]); s(OP.REG_LOG, parseNum(t[1]) & 0xFF, r); }
                else throw new Error('Unknown op: ' + cmd);
            }
            if (openIfs) throw new Error('IF without END');
            return steps;
        }

        function resolveIfs(steps) {      // turns IF/END into skip counts
                const out = [], open = [];
                for (const st of steps) {
                    if (st._end) { const i = open.pop(); out[i].b = out.length - i - 1; continue; }
                    if (st._if) open.push(out.length);
                    out.push({ ...st });
                }
                return out;
            }

        // v4 binary compiler matching Dongle LayoutFormat.h (4744 B)
        // Desugars SUPPRESS / UNSUPPRESS into SKIP_IF_NOT guards at step 0 (blocks re-trigger, lets running hooks finish)
        function compileLayoutBinary() {
            const blob = parseBlob();
            const usedRegs = new Set();
            for (let i = 0; i < state.vars.length; i++) usedRegs.add(i);

            // Pass 1: parse all non-empty hooks and record register usage + SUPPRESS/UNSUPPRESS directives
            const entries = [];
            for (const [k, body] of Object.entries(state.blocks)) {
                if (!body || !body.trim()) continue;
                const parts = k.split(':');
                const layIdx = getLayerIdx(parts[0]);
                if (layIdx < 0 || layIdx >= MAX_LAYERS) {
                    throw new Error(`Layer "${parts[0]}" exceeds v4 limit (max ${MAX_SHIFTS} shifts, L0..L${MAX_SHIFTS})`);
                }
                const trigName = parts[1], hkName = parts[2];
                const trigNorm = normTrigName(trigName);
                const periodicName = (trigName === 'LAYOUT' && hkName === 'PERIODIC' && parts[3]) ? parts[3] : '';
                let trig = 0, arg = 0;
                if (trigName === 'LAYOUT' && hkName === 'PERIODIC') {
                    trig = TRIG_ID.PERIODIC; arg = state.params[k] || 20;
                } else if (trigName === 'LAYOUT' && hkName === 'ON_ENTER') {
                    trig = TRIG_ID.LAYER_ENTER; arg = 0;
                } else if (trigName === 'LAYOUT' && hkName === 'ON_EXIT') {
                    trig = TRIG_ID.LAYER_EXIT; arg = 0;
                } else if (trigName === 'ENC' || trigName === 'ENC2') {
                    arg = 1; trig = hkName === 'ON_CW' ? TRIG_ID.ENC_CW : hkName === 'ON_CCW' ? TRIG_ID.ENC_CCW : TRIG_ID.ENC_CHANGE;
                } else if (trigName === 'JOY') {
                    trig = TRIG_ID.JOY_CHANGE; arg = 0;
                } else if (trigName === 'PAD') {
                    trig = hkName === 'ON_TAP' ? TRIG_ID.PAD_TAP : hkName === 'ON_TAP_2' ? TRIG_ID.PAD_TAP_2 : TRIG_ID.PAD_CHANGE; arg = 0;
                } else if (BTN_MAP[trigName] != null) {
                    arg = BTN_MAP[trigName];
                    trig = hkName === 'ON_RELEASE' ? TRIG_ID.RELEASE : hkName === 'ON_HOLD' ? TRIG_ID.HOLD : TRIG_ID.PRESS;
                } else continue;

                let rawSteps;
                    try { rawSteps = compileSteps(body, usedRegs); }
                    catch (e) { throw new Error(`${k}: ${e.message}`); }
                if (!rawSteps.length) continue;
                const hold = hkName === 'ON_HOLD'
                    ? Math.min(255, Math.max(1, Math.round((state.params[k] || 500) / 10))) : 0;
                entries.push({ key: k, layIdx, trigNorm, hkName, periodicName, trig, flags: state.suppress[k] ? 1 : 0, arg, rawSteps, hold });
            }

            // Pass 1.5: resolve SUPPRESS / UNSUPPRESS target hook indices
            const targetedSet = new Set();
            const warnings = [];
            for (const e of entries) {
                for (const st of e.rawSteps) {
                    if (!st._sup) continue;
                    const hits = matchSuppressTargets(st, entries);
                    st._hits = hits;
                    if (!hits.length) {
                        warnings.push(`"${st.raw}" matched no non-empty hook`);
                    } else if (st.mode === 'SUPPRESS') {
                        for (const h of hits) targetedSet.add(h);
                    }
                }
            }

            // Allocate hidden registers from R15 downward (skipping state.vars & explicit R<n> references)
            const targets = [...targetedSet].sort((a, b) => a - b);
            const freeRegs = [];
            for (let r = MAX_REGS - 1; r >= 0; r--) if (!usedRegs.has(r)) freeRegs.push(r);

            let supNote = '';
            let useBitmask = false;
            const regByEntry = {};
            const bitByEntry = {};
            let maskReg = -1, scratchReg = -1;

            if (targets.length > 0) {
                if (targets.length <= freeRegs.length) {
                    const allocated = [];
                    targets.forEach((entryIdx, i) => {
                        regByEntry[entryIdx] = freeRegs[i];
                        allocated.push(`R${freeRegs[i]}`);
                    });
                    supNote = `sup: ${allocated.join(',')}`;
                } else if (freeRegs.length >= 2 && targets.length <= 31) {
                    useBitmask = true;
                    maskReg = freeRegs[0];
                    scratchReg = freeRegs[1];
                    targets.forEach((entryIdx, i) => { bitByEntry[entryIdx] = i; });
                    supNote = `sup: R${maskReg}/R${scratchReg} (${targets.length}b)`;
                } else {
                    throw new Error(`Not enough free registers for SUPPRESS (${targets.length} target(s), ${freeRegs.length} free reg(s)). Free a var slot or add native firmware support.`);
                }
            }

            // Pass 2: expand SUPPRESS/UNSUPPRESS directives and prepend step-0 guard to targeted hooks
            const hooks = [], allSteps = [];
            for (let i = 0; i < entries.length; i++) {
                const e = entries[i];
                let bodySteps = [];
                for (const st of e.rawSteps) {
                    if (!st._sup) { bodySteps.push(st); continue; }
                    const activeHits = (st._hits || []).filter(h => targetedSet.has(h));
                    if (!activeHits.length) continue;
                    const isSup = st.mode === 'SUPPRESS';
                    if (useBitmask) {
                        let mask = 0;
                        for (const h of activeHits) mask |= (1 << bitByEntry[h]);
                        if (isSup) bodySteps.push({ op: OP.REG_OR, flags: 0, a: maskReg, b: 0, c: 0, val: mask });
                        else bodySteps.push({ op: OP.REG_AND, flags: 0, a: maskReg, b: 0, c: 0, val: (~mask) | 0 });
                    } else {
                        for (const h of activeHits) {
                            bodySteps.push({ op: OP.REG_SET, flags: 0, a: regByEntry[h], b: 0, c: 0, val: isSup ? 1 : 0 });
                        }
                    }
                }
                bodySteps = resolveIfs(bodySteps);
                if (!bodySteps.length) continue;
                const finalSteps = [];
                if (targetedSet.has(i)) {
                    if (useBitmask) {
                        finalSteps.push(
                            { op: OP.REG_SET, flags: 1, a: scratchReg, b: maskReg, c: 0, val: 0 },
                            { op: OP.REG_AND, flags: 0, a: scratchReg, b: 0, c: 0, val: (1 << bitByEntry[i]) },
                            { op: OP.SKIP_IF_NOT, flags: CMP.EQ, a: scratchReg, b: bodySteps.length, c: 0, val: 0 }
                        );
                    } else {
                        finalSteps.push({ op: OP.SKIP_IF_NOT, flags: CMP.EQ, a: regByEntry[i], b: bodySteps.length, c: 0, val: 0 });
                    }
                }
                finalSteps.push(...bodySteps);
                hooks.push({ layer: e.layIdx, trigger: e.trig, flags: e.flags, triggerArg: e.arg, stepOffset: allSteps.length, stepCount: finalSteps.length, hold: e.hold });
                allSteps.push(...finalSteps);
            }

            if (hooks.length > MAX_HOOKS) throw new Error('Too many hooks (max 64)');
            if (allSteps.length > MAX_STEPS) throw new Error('Too many steps (max 256)');

            const out = new Uint8Array(LAYOUT_SIZE);
            const dv = new DataView(out.buffer);
            hooks.forEach((h, i) => {
                const o = i * 10;
                dv.setUint8(o, h.layer); dv.setUint8(o + 1, h.trigger); dv.setUint8(o + 2, h.flags); dv.setUint8(o + 3, h.hold);
                dv.setUint16(o + 4, h.triggerArg, true); dv.setUint16(o + 6, h.stepOffset, true); dv.setUint16(o + 8, h.stepCount, true);
            });
            allSteps.forEach((st, i) => {
                const o = 640 + i * 12;
                dv.setUint8(o, st.op); dv.setUint8(o + 1, st.flags);
                dv.setUint16(o + 2, st.a, true); dv.setUint16(o + 4, st.b, true); dv.setUint16(o + 6, st.c, true); dv.setInt32(o + 8, st.val | 0, true);
            });
            out.set(blob, 3712);
            dv.setUint16(4736, hooks.length, true); dv.setUint16(4738, allSteps.length, true); dv.setUint16(4740, blob.length, true); dv.setUint16(4742, 0, true);
            $('capInfo').textContent = `${hooks.length}/${MAX_HOOKS} hooks | ${allSteps.length}/${MAX_STEPS} steps | ${blob.length}/${MAX_BLOB} blob${supNote ? ' | ' + supNote : ''}`;
            $('blobLen').textContent = `${blob.length} / ${MAX_BLOB} B`;
            $('blobLen').className = '';
            return { bin: out, hooks: hooks.length, steps: allSteps.length, blob: blob.length, supNote, warnings };
        }

        async function pushLayout(save) {
            saveEditorToState();
            try {
                const c = compileLayoutBinary();
                const warnTxt = c.warnings.length ? ` — WARN: ${c.warnings.join('; ')}` : '';
                if (IS_FILE) {
                    setStatus(`Compiled OK (${c.hooks} hooks, ${c.steps} steps${c.supNote ? ', ' + c.supNote : ''})${warnTxt} — offline, open from Dongle AP to push.`, c.warnings.length ? 'err' : 'ok');
                    return;
                }
                const rgb = hexToRgb($('layoutRgb').value).join(',');
                const nm = encodeURIComponent(state.name || 'UNNAMED');
                const qs = `?slot=${curSlot}&name=${nm}&rgb=${rgb}${save ? '&save=1' : ''}`;
                const fd = new FormData();
                fd.append('layout', new Blob([c.bin], { type: 'application/octet-stream' }), 'layout.bin');
                if (save) fd.append('source', serializeObj(state));
                const r = await fetch('/api/layout' + qs, { method: 'POST', body: fd });
                const j = await r.json();
                if (!r.ok || !j.ok) throw new Error(j.error || ('HTTP ' + r.status));
                setStatus((save ? `Saved slot ${curSlot}! (crc=${j.crc})` : `Applied to RAM (slot ${curSlot})`) + warnTxt, c.warnings.length ? 'err' : 'ok');
                if (save) fetchCatalog();
                pollStatus();
            } catch (e) { setStatus('Apply/Save error: ' + e.message, 'err'); }
        }
        $('applyBtn').onclick = () => pushLayout(false);
        $('saveBtn').onclick = () => pushLayout(true);

        async function fetchCatalog() {
            if (IS_FILE) return;
            try {
                const r = await fetch('/api/layouts', { cache: 'no-store' });
                if (!r.ok) return;
                const list = await r.json();
                if (Array.isArray(list) && list.length) {
                    catalog = list;
                    renderSlots();
                    const cur = catalog[curSlot];
                    if (cur && cur.used) {
                        state.name = cur.name;
                        $('layoutName').value = cur.name;
                        $('layoutRgb').value = rgbToHex(cur.rgb);
                    }
                }
            } catch { }
        }

        let polling = false, pollFails = 0, syncedMode = false, sawRegs = false;
        async function pollStatus() {
            if (IS_FILE || polling) return;
            polling = true;
            try {
                const r = await fetch('/api/status', { cache: 'no-store' });
                if (!r.ok) throw new Error();
                const d = await r.json();
                pollFails = 0;
                $('connDot').className = 'dot ' + (d.link ? 'ok' : 'warn');
                $('connTxt').textContent = d.link ? 'HMI OK' : 'No HMI';
                if (!syncedMode && (d.live_hid != null || d.live_phys != null)) {
                    if (d.live_hid != null) $('liveHid').checked = !!d.live_hid;
                    if (d.live_phys != null) $('livePhys').checked = !!d.live_phys;
                    syncedMode = true;
                }
                if (d.live_hid != null) $('hidMode').textContent = d.live_hid ? 'LIVE' : 'dry-run';
                if (d.live_phys != null) $('physMode').textContent = d.live_phys ? 'LIVE' : 'dry-run';
                $('foot').textContent = `STA ${d.mac || '--'} | AP ${d.ip || '192.168.4.1'} | Allowed GPIO: ${(d.allowed_gpio || []).join(', ') || '--'} | rx=${d.rx || 0} drop=${d.drop || 0}`;
                if (d.btns != null) updateLiveButtons(d.btns);
                const regs = Array.isArray(d.usr) ? d.usr : (Array.isArray(d.regs) ? d.regs : null);
                if (regs) {
                    sawRegs = true;
                    $('liveVarsBox').title = '';
                    liveUsr = regs;
                    renderLiveVars();
                } else if (!sawRegs) {
                    $('liveVarsBox').title = 'No usr/regs array in /api/status JSON yet';
                }
                if (Array.isArray(d.hid_log)) {
                    $('hidLog').textContent = d.hid_log.length ? d.hid_log.join('\n') : '(empty)';
                    $('hidLog').scrollTop = $('hidLog').scrollHeight;
                }
                if (Array.isArray(d.phys_log)) {
                    $('physLog').textContent = d.phys_log.length ? d.phys_log.join('\n') : '(empty)';
                    $('physLog').scrollTop = $('physLog').scrollHeight;
                }
            } catch {
                if (++pollFails >= 3) {
                    $('connDot').className = 'dot';
                    $('connTxt').textContent = 'Offline';
                }
            } finally {
                polling = false;
            }
        }

        async function loadSource(slot) {
            if (IS_FILE) return;
            const r = await fetch(`/api/source?slot=${slot}`, { cache: 'no-store' });
            if (!r.ok || slot !== curSlot) return;
            state = parseLayout(await r.text());
            curLayer = 'base'; curTrig = 'BTN_1'; curHook = 'ON_PRESS';
            renderAll();
        }

        renderHelpCats();
        renderHelpList();
        renderAll();
        if (!IS_FILE) {
            fetchCatalog().then(() => loadSource(curSlot));
            setInterval(pollStatus, 150);
            setInterval(paintHooks, 100);
        }
    </script>
</body>

</html>
)DAKTYL_HTML";

static constexpr size_t kIndexHtmlLen = sizeof(kIndexHtml) - 1;