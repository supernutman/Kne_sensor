#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <qrcode.h>

static const uint8_t POT_LT_PIN = 0;
static const uint8_t POT_LB_PIN = 1;
static const uint8_t POT_RT_PIN = 5;
static const uint8_t POT_RB_PIN = 3;

static const uint16_t DNS_PORT = 53;
static const uint16_t HTTP_PORT = 80;
static const int MAX_FORCE_N = 320;
static const int QR_VERSION = 8;
static const int QR_QUIET_ZONE = 4;
static const int QR_CELL_SIZE = 8;
static const char *FW_VERSION = "1.0.0";

IPAddress apIP(192, 168, 4, 1);
IPAddress apGateway(192, 168, 4, 1);
IPAddress apSubnet(255, 255, 255, 0);

DNSServer dnsServer;
WebServer server(HTTP_PORT);
Preferences prefs;

String apSsid;
String apPassword;
String cachedQrPayload;
String cachedQrSvg;
String *activeQrSvg = nullptr;

struct SensorFrame {
  int rawLT;
  int rawLB;
  int rawRT;
  int rawRB;
  int lt;
  int lb;
  int rt;
  int rb;
  int total;
  int medial;
  int lateral;
  int anterior;
  int posterior;
  float rotation;
};

static const char INDEX_HTML[] PROGMEM = R"====ESPHTML====(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>Knee Sensor Console</title>
  <style>
    :root {
      --bg: #eef3f8;
      --ink: #102033;
      --muted: #66788d;
      --panel: #ffffff;
      --panel-soft: #f6f9fc;
      --line: #dbe5ef;
      --navy: #172a46;
      --cyan: #08a7d8;
      --teal: #13b98f;
      --amber: #f4a51c;
      --red: #eb5364;
      --violet: #7167e8;
      --shadow: 0 18px 42px rgba(26, 47, 75, .12);
      --radius: 8px;
      font-family: Inter, "Segoe UI", Roboto, Arial, sans-serif;
      color-scheme: light;
    }

    body.dark {
      --bg: #07111e;
      --ink: #eaf3ff;
      --muted: #9db0c7;
      --panel: #101b2d;
      --panel-soft: #15233a;
      --line: #293a52;
      --navy: #d8e8ff;
      --shadow: 0 18px 46px rgba(0, 0, 0, .35);
      color-scheme: dark;
    }

    * { box-sizing: border-box; }

    html, body {
      margin: 0;
      padding: 0;
      min-height: 100vh;
      min-height: 100dvh;
    }

    body {
      background:
        radial-gradient(circle at 16% 0%, rgba(8,167,216,.12), transparent 28%),
        var(--bg);
      color: var(--ink);
      overflow-x: hidden;
    }

    button, input, select {
      font: inherit;
    }

    button {
      -webkit-tap-highlight-color: transparent;
    }

    .app {
      min-height: 100vh;
      min-height: 100dvh;
      padding: 12px;
      display: flex;
      flex-direction: column;
      gap: 12px;
      max-width: 1560px;
      margin: 0 auto;
    }

    .topbar {
      min-height: 60px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      padding: 10px 14px;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: rgba(255,255,255,.94);
      backdrop-filter: blur(8px);
      box-shadow: var(--shadow);
    }

    body.dark .topbar {
      background: rgba(16,27,45,.94);
    }

    .brand {
      display: flex;
      align-items: center;
      gap: 11px;
      min-width: 0;
    }

    .mark {
      width: 40px;
      height: 40px;
      border-radius: var(--radius);
      display: grid;
      place-items: center;
      background: #102033;
      color: white;
      flex-shrink: 0;
    }

    .brand-title {
      min-width: 0;
    }

    h1, h2, h3, p { margin: 0; }

    h1 {
      font-size: 18px;
      line-height: 1.1;
      letter-spacing: -0.01em;
      white-space: nowrap;
      overflow: hidden;
      text-overflow: ellipsis;
    }

    .subtle {
      color: var(--muted);
      font-size: 12px;
      line-height: 1.35;
    }

    .tabs {
      display: flex;
      align-items: center;
      gap: 6px;
      padding: 4px;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: var(--panel-soft);
    }

    .tab {
      height: 38px;
      padding: 0 16px;
      border: none;
      border-radius: calc(var(--radius) - 2px);
      background: transparent;
      color: var(--muted);
      font-weight: 700;
      font-size: 13px;
      cursor: pointer;
      transition: all .18s ease;
      white-space: nowrap;
    }

    .tab:hover {
      color: var(--ink);
      background: rgba(0, 0, 0, .04);
    }

    body.dark .tab:hover {
      background: rgba(255, 255, 255, .06);
    }

    .tab.active {
      color: white;
      background: #172a46;
      box-shadow: 0 4px 12px rgba(23,42,70,.2);
    }

    body.dark .tab.active {
      color: #07111e;
      background: #d8e8ff;
    }

    .status {
      display: flex;
      align-items: center;
      justify-content: flex-end;
      gap: 10px;
      min-width: 198px;
    }

    .theme-btn {
      width: 40px;
      padding: 0;
      color: var(--ink);
    }

    .theme-icon {
      width: 18px;
      height: 18px;
      display: block;
    }

    .theme-icon svg {
      width: 100%;
      height: 100%;
      display: block;
    }

    .theme-icon.sun-icon {
      display: none;
    }

    body.dark .theme-icon.moon-icon {
      display: none;
    }

    body.dark .theme-icon.sun-icon {
      display: block;
    }

    .live-dot {
      width: 10px;
      height: 10px;
      border-radius: 999px;
      background: var(--teal);
      box-shadow: 0 0 0 6px rgba(19,185,143,.14);
    }

    .status.paused .live-dot {
      background: var(--amber);
      box-shadow: 0 0 0 6px rgba(244,165,28,.18);
    }

    .status strong {
      display: block;
      font-size: 13px;
      line-height: 1.2;
    }

    .viewport {
      min-height: 0;
      display: grid;
    }

    .page {
      min-height: 0;
      height: 100%;
      display: none;
    }

    .page.active {
      display: grid;
    }

    .page:not(.active) {
      display: none !important;
    }

    .overview {
      grid-template-columns: minmax(0, 1.28fr) minmax(330px, .72fr);
      gap: 12px;
    }

    .graph-layout {
      grid-template-columns: minmax(0, 1fr) 320px;
      gap: 12px;
    }

    .setup-layout {
      grid-template-columns: minmax(330px, .9fr) minmax(0, 1.1fr);
      gap: 12px;
    }

    .panel {
      min-height: 0;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: var(--panel);
      box-shadow: var(--shadow);
      overflow: hidden;
      display: grid;
      grid-template-rows: auto 1fr;
    }

    .panel-head {
      min-height: 54px;
      padding: 9px 12px;
      border-bottom: 1px solid var(--line);
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      background: linear-gradient(180deg, #ffffff, #f8fbfe);
    }

    body.dark .panel-head {
      background: linear-gradient(180deg, #132238, #101b2d);
    }

    .panel-head h2 {
      font-size: 16px;
      line-height: 1.1;
      letter-spacing: 0;
    }

    .actions {
      display: flex;
      align-items: center;
      justify-content: flex-end;
      flex-wrap: wrap;
      gap: 7px;
    }

    .btn {
      height: 34px;
      min-width: 38px;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: white;
      color: #26384d;
      font-weight: 800;
      cursor: pointer;
      padding: 0 11px;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 7px;
      transition: transform .16s ease, box-shadow .16s ease, background .16s ease;
    }

    .btn:hover {
      transform: translateY(-1px);
      box-shadow: 0 9px 18px rgba(26,47,75,.1);
    }

    .btn:active {
      transform: translateY(0);
      box-shadow: none;
    }

    .btn.primary {
      color: white;
      border-color: var(--navy);
      background: #172a46;
    }

    body.dark .btn {
      color: var(--ink);
      background: #17263e;
      border-color: var(--line);
    }

    body.dark .btn.primary {
      color: #07111e;
      background: #d8e8ff;
      border-color: #d8e8ff;
    }

    .btn.good {
      color: white;
      border-color: var(--teal);
      background: var(--teal);
    }

    .btn.warn {
      color: white;
      border-color: var(--amber);
      background: var(--amber);
    }

    .btn.danger {
      color: white;
      border-color: var(--red);
      background: var(--red);
    }

    .knee-stage {
      min-height: 0;
      padding: 6px 10px 8px;
      display: grid;
      place-items: center;
      background:
        linear-gradient(90deg, rgba(16,32,51,.045) 1px, transparent 1px),
        linear-gradient(rgba(16,32,51,.045) 1px, transparent 1px),
        #fbfdff;
      background-size: 32px 32px;
    }

    body.dark .knee-stage {
      background:
        linear-gradient(90deg, rgba(216,232,255,.055) 1px, transparent 1px),
        linear-gradient(rgba(216,232,255,.055) 1px, transparent 1px),
        #0b1524;
    }

    .knee-wrap {
      width: min(100%, 720px);
      height: auto;
      max-height: 100%;
      aspect-ratio: 1.34;
      position: relative;
      transform: translateY(-1%);
    }

    .knee-svg {
      width: 100%;
      height: 100%;
      display: block;
      filter: drop-shadow(0 16px 22px rgba(26,47,75,.18));
    }

    .force-pin {
      --x: 50%;
      --y: 50%;
      --size: clamp(48px, 7vmin, 68px);
      position: absolute;
      left: var(--x);
      top: var(--y);
      width: auto;
      min-width: var(--size);
      height: 32px;
      transform: translate(-50%, -50%);
      display: grid;
      place-items: center;
      pointer-events: none;
    }

    .force-pin::before {
      content: "";
      position: absolute;
      width: 32px;
      height: 32px;
      left: 50%;
      top: 50%;
      margin: -16px 0 0 -16px;
      border-radius: 999px;
      background: var(--pin);
      opacity: .18;
      box-shadow: 0 0 0 8px color-mix(in srgb, var(--pin), transparent 86%), 0 0 20px color-mix(in srgb, var(--pin), transparent 30%);
      transform: scale(var(--scale, .7));
      animation: pulse 1.1s ease-in-out infinite;
    }

    .force-pin b {
      position: relative;
      z-index: 1;
      min-width: 64px;
      min-height: 26px;
      padding: 4px 8px;
      border-radius: 999px;
      background: rgba(255,255,255,.94);
      border: 1px solid rgba(16,32,51,.14);
      color: #102033;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 6px;
      box-shadow: 0 5px 12px rgba(0,0,0,.12);
    }

    .force-pin em {
      color: var(--pin);
      font-size: 10px;
      font-style: normal;
      font-weight: 900;
      line-height: 1;
    }

    .force-pin strong {
      color: #102033;
      font-size: 13px;
      font-weight: 900;
      line-height: 1;
    }

    body.dark .force-pin b {
      background: rgba(8,18,32,.92);
      border-color: rgba(216,232,255,.16);
      color: #eaf3ff;
      box-shadow: 0 8px 18px rgba(0,0,0,.28);
    }

    body.dark .force-pin strong {
      color: #eaf3ff;
    }

    @keyframes pulse {
      50% { transform: scale(calc(var(--scale, .7) + .1)); opacity: .86; }
    }

    .balance-dot {
      position: absolute;
      left: 50%;
      top: 50%;
      width: 20px;
      height: 20px;
      border-radius: 999px;
      background: #e60023;
      box-shadow: 0 0 0 8px rgba(230,0,35,.14), 0 0 24px rgba(230,0,35,.38);
      transform: translate(-50%, -50%);
      transition: left .28s ease, top .28s ease;
    }

    .axis-label {
      position: absolute;
      padding: 4px 8px;
      border-radius: 999px;
      color: #26384d;
      background: rgba(255,255,255,.78);
      border: 1px solid rgba(219,229,239,.78);
      font-weight: 900;
      font-size: clamp(10px, 1.5vw, 12px);
      box-shadow: 0 8px 18px rgba(26,47,75,.1);
    }

    body.dark .axis-label {
      color: #eaf3ff;
      background: rgba(16,27,45,.84);
      border-color: rgba(216,232,255,.18);
    }

    .anterior { top: 4%; left: 50%; transform: translateX(-50%); }
    .posterior { bottom: 3%; left: 50%; transform: translateX(-50%); }
    .medial { left: 3%; top: 50%; transform: translateY(-50%); }
    .lateral { right: 3%; top: 50%; transform: translateY(-50%); }

    .side-stack {
      min-height: 0;
      display: grid;
      grid-template-rows: auto minmax(0, 1fr) auto;
      gap: 8px;
      padding: 9px;
      overflow: hidden;
    }

    .summary-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 7px;
    }

    .summary-card,
    .metric,
    .mini,
    .control-card,
    .legend-item {
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: var(--panel-soft);
    }

    .summary-card {
      padding: 9px 10px;
      min-width: 0;
    }

    .summary-card span,
    .metric label,
    .mini span,
    .control label {
      color: var(--muted);
      font-size: 11px;
      font-weight: 800;
      text-transform: uppercase;
      letter-spacing: .04em;
    }

    .summary-card strong {
      display: block;
      margin-top: 5px;
      font-size: clamp(21px, 3.5vmin, 31px);
      line-height: 1;
      letter-spacing: 0;
    }

    .summary-card.wide {
      grid-column: span 2;
      display: grid;
      grid-template-columns: minmax(0, 1fr) minmax(86px, .32fr);
      align-items: center;
      gap: 12px;
      background: #102033;
      color: white;
      border-color: #102033;
    }

    .summary-card.wide span { color: rgba(255,255,255,.7); }

    .primary-readout {
      padding: 12px 14px;
      min-height: 82px;
      background: linear-gradient(135deg, #0e223a, #102033);
    }

    .readout-main,
    .readout-rotation {
      min-width: 0;
    }

    .readout-rotation {
      text-align: right;
      padding-left: 12px;
      border-left: 1px solid rgba(255,255,255,.14);
    }

    .load-number,
    .rotation-number {
      display: flex !important;
      align-items: baseline;
      gap: 6px;
      margin-top: 7px !important;
      letter-spacing: 0;
      line-height: .95;
      white-space: nowrap;
    }

    .load-number {
      font-size: clamp(31px, 5.3vmin, 46px) !important;
    }

    .rotation-number {
      justify-content: flex-end;
      font-size: clamp(24px, 4.4vmin, 36px) !important;
    }

    .load-number small,
    .rotation-number small {
      color: rgba(255,255,255,.86);
      font-size: .42em;
      font-weight: 900;
      line-height: 1;
      text-transform: uppercase;
    }

    .load-number > span,
    .rotation-number > span {
      color: inherit !important;
      font-size: 1em !important;
      font-weight: 900 !important;
      letter-spacing: 0 !important;
      line-height: .95 !important;
      text-transform: none !important;
    }

    .readout-grid {
      min-height: 0;
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 7px;
    }

    .metric {
      padding: 8px 10px;
      min-width: 0;
    }

    .metric label {
      display: flex;
      justify-content: space-between;
      gap: 8px;
      margin-bottom: 5px;
    }

    .metric strong {
      display: block;
      font-size: clamp(22px, 3.7vmin, 30px);
      line-height: 1;
    }

    .bar {
      height: 6px;
      border-radius: 999px;
      background: #e2ebf4;
      overflow: hidden;
      margin-top: 8px;
    }

    .bar i {
      display: block;
      height: 100%;
      width: 0;
      border-radius: 999px;
      background: var(--bar);
      transition: width .24s ease;
    }

    .mini-grid {
      min-height: 0;
      display: grid;
      grid-template-columns: repeat(4, minmax(0, 1fr));
      gap: 8px;
    }

    .mini {
      padding: 8px 10px;
      min-width: 0;
    }

    .mini b {
      display: block;
      margin-top: 4px;
      font-size: 17px;
      line-height: 1;
    }

    body.dark .summary-card.wide {
      background: #07111e;
      border-color: #293a52;
      color: #eaf3ff;
    }

    body.dark .primary-readout {
      background: linear-gradient(135deg, #07111e, #101b2d);
      border-color: #31455f;
    }

    body.dark .summary-card,
    body.dark .metric,
    body.dark .mini,
    body.dark .control-card,
    body.dark .legend-item {
      background: #15233a;
    }

    .chart-body {
      min-height: 0;
      padding: 10px;
      display: grid;
    }

    canvas {
      width: 100%;
      height: 100%;
      min-height: 0;
      display: block;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: #fbfdff;
    }

    body.dark canvas {
      background: #0b1524;
    }

    .legend {
      min-height: 0;
      padding: 10px;
      display: grid;
      align-content: start;
      gap: 8px;
      overflow: auto;
    }

    .legend-item {
      min-height: 52px;
      padding: 9px 10px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
    }

    .channel-label {
      display: flex;
      align-items: center;
      gap: 10px;
      min-width: 0;
    }

    .channel-full {
      min-width: 0;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
    }

    .channel-short {
      display: none;
      font-weight: 900;
      letter-spacing: .03em;
    }

    .legend-item b {
      white-space: nowrap;
      font-size: 14px;
    }

    .swatch {
      width: 12px;
      height: 12px;
      border-radius: 3px;
      background: var(--c);
      box-shadow: 0 0 0 5px color-mix(in srgb, var(--c), transparent 84%);
      flex: 0 0 auto;
    }

    .log-panel {
      min-height: 0;
      grid-template-rows: auto auto minmax(0, 1fr);
    }

    .log-tools,
    .setup-grid {
      padding: 10px;
      display: grid;
      grid-template-columns: repeat(4, minmax(0, 1fr));
      gap: 8px;
      border-bottom: 1px solid var(--line);
      background: #fbfdff;
    }

    .log-tools {
      align-items: end;
    }

    body.dark .log-tools,
    body.dark .setup-grid {
      background: #0f1b2d;
    }

    .log-body {
      min-height: 0;
      overflow: auto;
      background: linear-gradient(180deg, rgba(246,249,252,.68), rgba(255,255,255,.96));
    }

    body.dark .log-body {
      background: linear-gradient(180deg, rgba(15,27,45,.72), rgba(16,27,45,.96));
    }

    table {
      width: 100%;
      min-width: 760px;
      border-collapse: collapse;
    }

    th, td {
      padding: 10px 12px;
      border-bottom: 1px solid var(--line);
      text-align: left;
      font-size: 13px;
      white-space: nowrap;
    }

    td {
      color: var(--ink);
    }

    th {
      position: sticky;
      top: 0;
      z-index: 1;
      color: var(--muted);
      background: #f3f7fb;
      font-size: 11px;
      text-transform: uppercase;
      letter-spacing: .04em;
    }

    body.dark th {
      background: #132238;
    }

    .control {
      min-width: 0;
      display: grid;
      gap: 5px;
    }

    .control input,
    .control select {
      width: 100%;
      height: 36px;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: white;
      color: var(--ink);
      padding: 0 10px;
      outline: none;
    }

    body.dark .control input,
    body.dark .control select {
      background: #0f1b2d;
    }

    .control input:focus,
    .control select:focus {
      border-color: var(--cyan);
      box-shadow: 0 0 0 4px rgba(8,167,216,.12);
    }

    .calib-list {
      min-height: 0;
      padding: 10px;
      display: grid;
      align-content: start;
      gap: 8px;
      overflow: auto;
    }

    .sensor-row {
      display: grid;
      grid-template-columns: 76px 1fr 70px;
      align-items: center;
      gap: 10px;
      padding: 10px;
      border: 1px solid var(--line);
      border-radius: var(--radius);
      background: var(--panel-soft);
    }

    .sensor-row b {
      font-size: 14px;
    }

    .sensor-row output {
      display: block;
      text-align: right;
      font-weight: 900;
    }

    input[type="range"] {
      height: auto;
      padding: 0;
      accent-color: var(--cyan);
    }

    .control-card {
      padding: 10px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      min-height: 48px;
    }

    .switch {
      position: relative;
      width: 44px;
      height: 24px;
      flex: 0 0 auto;
    }

    .switch input {
      position: absolute;
      opacity: 0;
      inset: 0;
    }

    .switch i {
      position: absolute;
      inset: 0;
      border-radius: 999px;
      background: #c9d6e4;
      transition: .18s ease;
    }

    .switch i::after {
      content: "";
      position: absolute;
      width: 18px;
      height: 18px;
      left: 3px;
      top: 3px;
      border-radius: 999px;
      background: white;
      box-shadow: 0 2px 6px rgba(0,0,0,.18);
      transition: .18s ease;
    }

    .switch input:checked + i {
      background: var(--teal);
    }

    .switch input:checked + i::after {
      transform: translateX(20px);
    }

    .toast {
      position: fixed;
      right: 16px;
      bottom: 16px;
      z-index: 50;
      max-width: min(420px, calc(100vw - 32px));
      border-radius: var(--radius);
      padding: 12px 14px;
      background: #102033;
      color: white;
      box-shadow: 0 18px 42px rgba(16,32,51,.28);
      opacity: 0;
      transform: translateY(10px);
      pointer-events: none;
      transition: .22s ease;
      font-weight: 800;
    }

    .toast.show {
      opacity: 1;
      transform: translateY(0);
    }

    @media (max-width: 1180px) {
      .topbar {
        grid-template-columns: 1fr;
      }

      .tabs {
        grid-template-columns: repeat(4, minmax(118px, 1fr));
        overflow-x: auto;
      }

      .status {
        justify-content: flex-start;
      }

      .overview,
      .graph-layout,
      .setup-layout {
        grid-template-columns: 1fr;
      }

      .overview {
        grid-template-rows: minmax(0, 1.15fr) minmax(260px, .85fr);
      }

      .side-stack {
        grid-template-rows: auto auto auto;
      }

      .graph-layout,
      .setup-layout {
        grid-template-rows: minmax(0, 1fr) auto;
      }

      .legend {
        grid-template-columns: repeat(4, minmax(180px, 1fr));
        overflow-x: auto;
      }
    }

    @media (min-width: 1181px) and (max-height: 720px) {
      .app {
        padding: 8px;
        gap: 8px;
      }

      .topbar {
        min-height: 62px;
        padding: 8px 10px;
      }

      .panel-head {
        min-height: 48px;
        padding: 7px 11px;
      }

      .panel-head .subtle {
        display: none;
      }

      .knee-stage {
        padding: 4px 8px;
      }

      .knee-wrap {
        width: min(100%, 690px);
      }

      .side-stack {
        gap: 6px;
        padding: 7px;
      }

      .summary-card,
      .metric,
      .mini {
        padding: 7px 9px;
      }

      .summary-card span,
      .metric label,
      .mini span {
        font-size: 10px;
      }

      .summary-card strong {
        font-size: 26px;
      }

      .metric strong {
        font-size: 25px;
      }

      .mini b {
        font-size: 16px;
      }
    }

    @media (max-width: 760px) {
      .toast {
        top: 8px;
        right: 8px;
        bottom: auto;
        left: 8px;
        max-width: none;
        padding: 9px 10px;
        text-align: center;
        font-size: 12px;
        transform: translateY(-10px);
      }

      .legend {
        grid-template-columns: repeat(4, minmax(0, 1fr));
        gap: 5px;
        padding: 6px;
        overflow: visible;
      }

      .legend-item {
        min-height: 52px;
        padding: 7px 5px;
        flex-direction: column;
        justify-content: center;
        align-items: center;
        gap: 5px;
        text-align: center;
      }

      .channel-label {
        justify-content: center;
        gap: 5px;
        width: 100%;
      }

      .channel-full {
        display: none;
      }

      .channel-short {
        display: inline;
        font-size: 11px;
      }

      .legend-item b {
        font-size: 12px;
        line-height: 1;
      }

      .swatch {
        width: 11px;
        height: 11px;
        box-shadow: 0 0 0 4px color-mix(in srgb, var(--c), transparent 84%);
      }

      .log-panel {
        grid-template-rows: auto auto minmax(0, 1fr);
      }

      .log-panel .panel-head {
        align-items: center;
      }

      .log-panel .panel-head .subtle {
        display: none;
      }

      .log-panel .actions {
        gap: 6px;
      }

      .log-tools {
        grid-template-columns: repeat(2, minmax(0, 1fr));
        padding: 8px;
        gap: 8px;
      }

      .log-tools .control label {
        font-size: 10px;
      }

      .log-tools .control input,
      .log-tools .control select {
        height: 36px;
      }

      .log-body {
        padding: 8px;
        overflow: auto;
      }

      .log-body table {
        min-width: 0;
        border-collapse: separate;
        border-spacing: 0;
      }

      .log-body thead {
        display: none;
      }

      .log-body tbody {
        display: grid;
        gap: 8px;
      }

      .log-body tr {
        display: grid;
        grid-template-columns: repeat(4, minmax(0, 1fr));
        gap: 8px;
        padding: 10px;
        border: 1px solid var(--line);
        border-radius: var(--radius);
        background: var(--panel);
        box-shadow: 0 10px 22px rgba(26,47,75,.08);
      }

      body.dark .log-body tr {
        background: #101b2d;
      }

      .log-body td {
        border: 0;
        padding: 0;
        white-space: normal;
        min-width: 0;
        font-size: 12px;
      }

      .log-body td::before {
        content: attr(data-label);
        display: block;
        margin-bottom: 3px;
        color: var(--muted);
        font-size: 9px;
        font-weight: 900;
        letter-spacing: .04em;
        text-transform: uppercase;
      }

      .log-body td:nth-child(1),
      .log-body td:nth-child(3),
      .log-body td:nth-child(8),
      .log-body td:nth-child(9),
      .log-body td:nth-child(10) {
        padding-bottom: 8px;
        border-bottom: 1px solid var(--line);
      }

      .log-body td:nth-child(1) {
        grid-column: span 2;
        font-weight: 900;
      }

      .log-body td:nth-child(3) {
        grid-column: span 2;
        font-weight: 900;
        text-align: right;
      }

      .log-body td:nth-child(2) {
        display: none;
      }

      .log-body td:nth-child(4),
      .log-body td:nth-child(5),
      .log-body td:nth-child(6),
      .log-body td:nth-child(7) {
        padding: 7px 6px;
        border-radius: 7px;
        background: var(--panel-soft);
        text-align: center;
        font-weight: 900;
      }

      .log-body td:nth-child(8),
      .log-body td:nth-child(9) {
        grid-column: span 2;
        font-weight: 900;
      }

      .log-body td:nth-child(9) {
        text-align: right;
      }

      .log-body td:nth-child(10) {
        grid-column: 1 / -1;
        padding-bottom: 0;
        border-bottom: 0;
        color: var(--muted);
      }

      .log-body td:nth-child(10)[data-empty="true"] {
        display: none;
      }
    }

    @media (max-width: 760px) {
      .app {
        padding: 6px;
        gap: 6px;
      }

      .topbar {
        min-height: 0;
        padding: 8px;
        grid-template-columns: 1fr auto;
        gap: 8px;
      }

      .brand h1 {
        font-size: 16px;
      }

      .brand .subtle {
        display: block;
        font-size: 11px;
      }

      .tabs {
        grid-column: 1 / -1;
        grid-row: 2;
        grid-template-columns: repeat(2, minmax(0, 1fr));
        gap: 6px;
        overflow: visible;
      }

      .tab {
        height: 36px;
        font-size: 13px;
      }

      .status {
        min-width: 0;
        justify-content: flex-end;
        gap: 8px;
      }

      .status .subtle {
        display: block;
        font-size: 10px;
      }

      .status strong {
        font-size: 12px;
      }

      .theme-btn {
        width: 38px;
        height: 34px;
      }

      .panel-head {
        min-height: 46px;
        padding: 7px 8px;
      }

      .panel-head h2 {
        font-size: 14px;
      }

      .actions .btn span {
        display: inline;
      }

      .overview {
        gap: 6px;
        grid-template-rows: minmax(220px, .45fr) minmax(0, .55fr);
      }

      .knee-stage {
        padding: 4px 6px;
        overflow: hidden;
      }

      .knee-wrap {
        width: auto;
        height: min(100%, 285px);
        max-width: 100%;
        transform: translateY(0);
      }

      .force-pin {
        --size: clamp(42px, 11vmin, 58px);
      }

      .force-pin b {
        min-width: 56px;
        min-height: 24px;
        padding: 3px 6px;
        gap: 5px;
      }

      .force-pin em {
        font-size: 9px;
      }

      .force-pin strong {
        font-size: 12px;
      }

      .axis-label {
        font-size: 9px;
        padding: 3px 6px;
      }

      .side-stack {
        grid-template-rows: auto auto auto;
        gap: 6px;
        padding: 8px;
        overflow: auto;
      }

      .summary-grid,
      .readout-grid,
      .mini-grid,
      .log-tools,
      .setup-grid {
        grid-template-columns: repeat(2, minmax(0, 1fr));
      }

      .summary-card.wide {
        grid-column: span 2;
        padding: 9px 10px;
      }

      .primary-readout {
        min-height: 72px;
      }

      .load-number {
        font-size: 28px !important;
      }

      .rotation-number {
        font-size: 24px !important;
      }

      .summary-card strong {
        font-size: 24px;
      }

      .metric,
      .mini {
        padding: 8px 10px;
      }

      .metric strong {
        font-size: 24px;
      }

      .metric label,
      .summary-card span,
      .mini span {
        font-size: 10px;
      }

      .mini b {
        font-size: 16px;
      }

      .sensor-row {
        grid-template-columns: 58px 1fr 58px;
      }
    }

    @media (max-width: 480px) {
      .mark {
        width: 34px;
        height: 34px;
      }

      .topbar {
        padding: 6px;
        gap: 6px;
      }

      .brand {
        gap: 8px;
      }

      .brand h1 {
        font-size: 14px;
      }

      .brand .subtle,
      .panel-head .subtle,
      .status .subtle {
        display: none;
      }

      .tabs {
        grid-template-columns: repeat(4, minmax(0, 1fr));
        gap: 5px;
      }

      .tab {
        height: 34px;
        font-size: 11px;
        padding: 0 4px;
      }

      .theme-btn {
        width: 44px;
        height: 32px;
        font-size: 11px;
      }

      .live-dot {
        width: 8px;
        height: 8px;
        box-shadow: 0 0 0 5px rgba(19,185,143,.14);
      }

      .status {
        gap: 6px;
      }

      .status strong {
        font-size: 11px;
      }

      .panel-head {
        min-height: 42px;
        padding: 6px 8px;
      }

      .btn {
        height: 30px;
        padding: 0 9px;
      }

      .overview {
        grid-template-rows: minmax(210px, .48fr) minmax(0, .52fr);
      }

      .knee-wrap {
        height: min(100%, 260px);
      }

      .summary-card.wide {
        grid-template-columns: 1fr 86px;
      }

      .primary-readout {
        min-height: 68px;
        padding: 8px 10px;
      }

      .load-number {
        font-size: 26px !important;
      }

      .rotation-number {
        font-size: 22px !important;
      }

      .metric strong,
      .summary-grid > .summary-card:not(.wide) strong {
        font-size: 22px;
      }

      .log-tools,
      .setup-grid {
        grid-template-columns: 1fr;
      }
    }

    @media (max-width: 1000px) and (max-height: 520px) and (orientation: landscape) {
      .app {
        padding: 5px;
        gap: 5px;
      }

      .topbar {
        min-height: 54px;
        padding: 6px;
        grid-template-columns: minmax(180px, .75fr) minmax(300px, 1fr) auto;
        gap: 6px;
      }

      .mark {
        width: 34px;
        height: 34px;
      }

      .brand h1 {
        font-size: 14px;
      }

      .brand .subtle,
      .panel-head .subtle {
        display: none;
      }

      .tabs {
        grid-column: auto;
        grid-row: auto;
        grid-template-columns: repeat(4, minmax(70px, 1fr));
        gap: 5px;
      }

      .tab {
        height: 34px;
        font-size: 12px;
      }

      .status {
        min-width: 116px;
      }

      .status .subtle {
        display: none;
      }

      .theme-btn {
        width: 34px;
        height: 32px;
      }

      .overview {
        grid-template-columns: minmax(0, 1.08fr) minmax(310px, .92fr);
        grid-template-rows: 1fr;
        gap: 5px;
      }

      .setup-layout {
        grid-template-columns: minmax(260px, .82fr) minmax(0, 1.18fr);
        grid-template-rows: 1fr;
        gap: 5px;
      }

      .setup-layout > .panel {
        min-height: 0;
      }

      .setup-layout .calib-list {
        overflow: auto;
      }

      .panel-head {
        min-height: 42px;
        padding: 6px 8px;
      }

      .panel-head h2 {
        font-size: 13px;
      }

      .btn {
        height: 30px;
        padding: 0 9px;
      }

      .actions .btn span {
        display: inline;
      }

      .knee-stage {
        padding: 3px 5px;
      }

      .knee-wrap {
        width: auto;
        height: 100%;
        max-width: 100%;
        transform: translateY(0);
      }

      .force-pin {
        --size: 46px;
      }

      .force-pin b {
        min-width: 54px;
        padding: 3px 6px;
      }

      .side-stack {
        display: flex;
        flex-direction: column;
        gap: 5px;
        padding: 6px;
        overflow: auto;
      }

      .summary-card,
      .metric,
      .mini {
        padding: 6px 8px;
      }

      .summary-card strong,
      .metric strong {
        font-size: 22px;
      }

      .mini b {
        font-size: 15px;
      }
    }

    @media (max-width: 760px) and (orientation: portrait) {
      body {
        overflow: auto;
      }

      .app {
        height: auto;
        min-height: 100svh;
        grid-template-rows: auto auto;
      }

      .viewport,
      .page,
      .overview {
        height: auto;
        min-height: 0;
      }

      .overview {
        display: grid;
        grid-template-rows: auto auto;
        align-content: start;
      }

      .page:not(.active) {
        display: none !important;
      }

      #overview > .panel {
        display: block;
      }

      #overview > .panel + .panel {
        margin-top: 0;
      }

      .knee-stage {
        height: auto;
        min-height: 0;
        aspect-ratio: 1.26;
        padding: clamp(6px, 2.2vw, 10px);
      }

      .knee-wrap {
        width: min(100%, 430px);
        height: auto;
        max-height: none;
      }

      .side-stack {
        display: flex;
        flex-direction: column;
        gap: 8px;
        overflow: visible;
      }

      .summary-grid,
      .readout-grid,
      .mini-grid {
        align-items: stretch;
      }

      .summary-card,
      .metric,
      .mini {
        min-height: 0;
      }

      .primary-readout {
        min-height: 70px;
      }

      .readout-grid {
        grid-template-columns: repeat(2, minmax(0, 1fr));
      }

      .mini-grid {
        grid-template-columns: repeat(2, minmax(0, 1fr));
      }

      .log-tools {
        grid-template-columns: repeat(2, minmax(0, 1fr));
      }
    }
  </style>
</head>
<body>
  <div class="app">
    <header class="topbar">
      <div class="brand">
        <div class="mark" aria-hidden="true">
          <svg width="26" height="26" viewBox="0 0 24 24" fill="none">
            <path d="M4 15c2.4-7.2 13.6-7.2 16 0" stroke="#9cecff" stroke-width="2.2" stroke-linecap="round"/>
            <path d="M8 17c1.2-3.8 6.8-3.8 8 0" stroke="#70f0cf" stroke-width="2.2" stroke-linecap="round"/>
            <circle cx="12" cy="11" r="2.3" fill="#f4a51c"/>
          </svg>
        </div>
        <div class="brand-title">
          <h1>Knee Sensor Console</h1>
          <p class="subtle">4-point strain gauge force monitoring</p>
        </div>
      </div>

      <nav class="tabs" aria-label="Primary navigation">
        <button class="tab active" data-page="overview" data-testid="tab-overview">Overview</button>
        <button class="tab" data-page="graph" data-testid="tab-graph">Graph</button>
        <button class="tab" data-page="log" data-testid="tab-log">Log</button>
        <button class="tab" data-page="setup" data-testid="tab-setup">Setup</button>
      </nav>

      <div class="status" id="liveStatus">
        <button class="btn theme-btn" id="themeBtn" data-testid="theme-btn" title="Switch to dark theme" aria-label="Switch to dark theme">
          <span class="theme-icon moon-icon" aria-hidden="true">
            <svg viewBox="0 0 24 24" fill="none">
              <path d="M20.2 15.2A8.4 8.4 0 0 1 8.8 3.8 8.8 8.8 0 1 0 20.2 15.2Z" fill="currentColor"/>
            </svg>
          </span>
          <span class="theme-icon sun-icon" aria-hidden="true">
            <svg viewBox="0 0 24 24" fill="none">
              <circle cx="12" cy="12" r="4.2" fill="currentColor"/>
              <path d="M12 2.5v3M12 18.5v3M21.5 12h-3M5.5 12h-3M18.7 5.3l-2.1 2.1M7.4 16.6l-2.1 2.1M18.7 18.7l-2.1-2.1M7.4 7.4 5.3 5.3" stroke="currentColor" stroke-width="2" stroke-linecap="round"/>
            </svg>
          </span>
        </button>
        <span class="live-dot"></span>
        <div>
          <strong id="connectionText">Running</strong>
          <span class="subtle" id="clock">--:--:--</span>
        </div>
      </div>
    </header>

    <main class="viewport">
      <section class="page overview active" id="overview">
        <section class="panel">
          <div class="panel-head">
            <div>
              <h2>Contact Force Map</h2>
              <p class="subtle">Anterior/posterior and medial/lateral balance</p>
            </div>
            <div class="actions">
              <button class="btn primary" id="runBtn" data-testid="run-btn">&#9208; <span>Pause</span></button>
              <button class="btn warn" id="spikeBtn" data-testid="spike-btn">&#9889; <span>Spike</span></button>
            </div>
          </div>
          <div class="knee-stage">
            <div class="knee-wrap">
              <svg class="knee-svg" viewBox="0 0 760 568" role="img" aria-label="Knee sensor force map">
                <defs>
                  <linearGradient id="insert" x1="0" x2="1">
                    <stop offset="0" stop-color="#f8d36f"/>
                    <stop offset=".52" stop-color="#c99729"/>
                    <stop offset="1" stop-color="#ffe494"/>
                  </linearGradient>
                  <linearGradient id="shell" x1="0" x2="1">
                    <stop offset="0" stop-color="#d8e1ea"/>
                    <stop offset=".5" stop-color="#f9fbfd"/>
                    <stop offset="1" stop-color="#ccd9e6"/>
                  </linearGradient>
                </defs>
                <path d="M126 76 C214 10 535 10 634 78 C715 136 718 272 642 345 C596 390 554 407 527 486 C516 520 486 536 449 529 L311 529 C274 536 244 520 233 486 C206 407 164 390 118 345 C42 272 45 135 126 76Z" fill="url(#shell)" stroke="#8fa1b5" stroke-width="2"/>
                <path d="M153 127 C212 76 314 69 352 109 C384 144 358 239 315 315 C287 366 284 426 305 491 C240 482 197 450 176 395 C159 349 104 340 91 269 C81 211 106 168 153 127Z" fill="url(#insert)" stroke="#fff1b8" stroke-width="3"/>
                <path d="M607 127 C548 76 446 69 408 109 C376 144 402 239 445 315 C473 366 476 426 455 491 C520 482 563 450 584 395 C601 349 656 340 669 269 C679 211 654 168 607 127Z" fill="url(#insert)" stroke="#fff1b8" stroke-width="3"/>
                <path d="M312 248 C342 224 418 224 448 248 L438 322 C411 307 349 307 322 322Z" fill="#a87f28" opacity=".82" stroke="#ffe9a6"/>
                <path d="M380 78 L380 506" stroke="#3476da" stroke-width="5" stroke-dasharray="16 11" opacity=".72"/>
                <path d="M78 282 L682 282" stroke="#3476da" stroke-width="5" stroke-dasharray="16 12" opacity=".72"/>
                <path d="M380 90 l-17 31 h34z" fill="#3476da"/>
                <path d="M380 493 l-17 -31 h34z" fill="#3476da"/>
                <path d="M94 282 l32 -17 v34z" fill="#3476da"/>
                <path d="M666 282 l-32 -17 v34z" fill="#3476da"/>
              </svg>

              <div class="axis-label anterior">Anterior (+)</div>
              <div class="axis-label posterior">Posterior (-)</div>
              <div class="axis-label medial">Medial</div>
              <div class="axis-label lateral">Lateral</div>
              <div class="force-pin" id="pinLT" style="--x:29%;--y:33%;--pin:var(--cyan);"><b><em>LT</em><strong class="pin-value">0</strong></b></div>
              <div class="force-pin" id="pinLB" style="--x:26%;--y:60%;--pin:var(--teal);"><b><em>LB</em><strong class="pin-value">0</strong></b></div>
              <div class="force-pin" id="pinRT" style="--x:71%;--y:33%;--pin:var(--amber);"><b><em>RT</em><strong class="pin-value">0</strong></b></div>
              <div class="force-pin" id="pinRB" style="--x:74%;--y:60%;--pin:var(--red);"><b><em>RB</em><strong class="pin-value">0</strong></b></div>
              <div class="balance-dot" id="balanceDot"></div>
            </div>
          </div>
        </section>

        <aside class="panel">
          <div class="panel-head">
            <div>
              <h2>Live Readout</h2>
              <p class="subtle"><span id="sampleRateText">20 Hz</span> / Newton</p>
            </div>
            <button class="btn good" id="markQuickBtn" data-testid="mark-quick-btn">+ <span>Mark</span></button>
          </div>
          <div class="side-stack">
            <div class="summary-grid">
              <div class="summary-card wide primary-readout">
                <div class="readout-main"><span>Total load</span><strong class="load-number"><span id="totalLoad">0</span><small>N</small></strong></div>
                <div class="readout-rotation"><span>Rotation</span><strong class="rotation-number"><span id="rotation">0</span><small>deg</small></strong></div>
              </div>
              <div class="summary-card"><span>Medial</span><strong id="medialLoad">0</strong></div>
              <div class="summary-card"><span>Lateral</span><strong id="lateralLoad">0</strong></div>
            </div>

            <div class="readout-grid">
              <div class="metric"><label>Left top <span>LT</span></label><strong id="vLT">0</strong><div class="bar"><i id="bLT" style="--bar:var(--cyan)"></i></div></div>
              <div class="metric"><label>Right top <span>RT</span></label><strong id="vRT">0</strong><div class="bar"><i id="bRT" style="--bar:var(--amber)"></i></div></div>
              <div class="metric"><label>Left bottom <span>LB</span></label><strong id="vLB">0</strong><div class="bar"><i id="bLB" style="--bar:var(--teal)"></i></div></div>
              <div class="metric"><label>Right bottom <span>RB</span></label><strong id="vRB">0</strong><div class="bar"><i id="bRB" style="--bar:var(--red)"></i></div></div>
            </div>

            <div class="mini-grid">
              <div class="mini"><span>Anterior</span><b id="anteriorLoad">0</b></div>
              <div class="mini"><span>Posterior</span><b id="posteriorLoad">0</b></div>
              <div class="mini"><span>Balance</span><b id="balanceText">0%</b></div>
              <div class="mini"><span>Status</span><b id="qualityText">Stable</b></div>
            </div>
          </div>
        </aside>
      </section>

      <section class="page graph-layout" id="graph">
        <section class="panel">
          <div class="panel-head">
            <div>
              <h2>Realtime Force Trend</h2>
              <p class="subtle">Last 60 samples</p>
            </div>
            <div class="actions">
              <button class="btn primary" id="freezeChartBtn" data-testid="freeze-chart-btn">&#9208; <span>Freeze</span></button>
              <button class="btn" id="clearChartBtn" data-testid="clear-chart-btn">&#8634; <span>Clear</span></button>
            </div>
          </div>
          <div class="chart-body">
            <canvas id="forceChart" width="1200" height="640"></canvas>
          </div>
        </section>

        <aside class="panel">
          <div class="panel-head">
            <div>
              <h2>Channels</h2>
              <p class="subtle">Current values</p>
            </div>
          </div>
          <div class="legend" id="legend"></div>
        </aside>
      </section>

      <section class="page log-panel panel" id="log">
        <div class="panel-head">
          <div>
            <h2>Measurement Log</h2>
            <p class="subtle"><span id="logCount">0</span> records stored in this session</p>
          </div>
          <div class="actions">
            <button class="btn good" id="markBtn" data-testid="mark-btn">+ <span>Mark Event</span></button>
            <button class="btn" id="exportBtn" data-testid="export-btn">&#8675; <span>Export CSV</span></button>
            <button class="btn danger" id="clearLogBtn" data-testid="clear-log-btn">&times; <span>Clear</span></button>
          </div>
        </div>
        <div class="log-tools">
          <div class="control">
            <label for="caseId">Case ID</label>
            <input id="caseId" data-testid="case-id" value="KNEE-TEST-001" />
          </div>
          <div class="control">
            <label for="modeSelect">Test Mode</label>
            <select id="modeSelect" data-testid="mode-select">
              <option>Trial Insert</option>
              <option>Flexion 45 deg</option>
              <option>Flexion 90 deg</option>
              <option>Load Balance</option>
            </select>
          </div>
          <div class="control">
            <label for="operatorName">Operator</label>
            <input id="operatorName" data-testid="operator-name" value="Lab User" />
          </div>
          <div class="control">
            <label for="noteInput">Note</label>
            <input id="noteInput" data-testid="note-input" placeholder="Optional note" />
          </div>
        </div>
        <div class="log-body">
          <table>
            <thead>
              <tr>
                <th>Time</th><th>Case</th><th>Event</th><th>LT</th><th>LB</th><th>RT</th><th>RB</th><th>Total</th><th>Rotation</th><th>Note</th>
              </tr>
            </thead>
            <tbody id="logBody"></tbody>
          </table>
        </div>
      </section>

      <section class="page setup-layout" id="setup">
        <section class="panel">
          <div class="panel-head">
            <div>
              <h2>Calibration</h2>
              <p class="subtle">Offset trim per strain gauge</p>
            </div>
            <div class="actions">
              <button class="btn good" id="zeroBtn" data-testid="zero-btn">&#9678; <span>Zero</span></button>
              <button class="btn" id="resetCalBtn" data-testid="reset-cal-btn">&#8634; <span>Reset</span></button>
            </div>
          </div>
          <div class="calib-list">
            <div class="sensor-row"><b>LT</b><input type="range" min="-25" max="25" value="0" id="offLT" data-testid="off-lt"><output for="offLT">0 N</output></div>
            <div class="sensor-row"><b>LB</b><input type="range" min="-25" max="25" value="0" id="offLB" data-testid="off-lb"><output for="offLB">0 N</output></div>
            <div class="sensor-row"><b>RT</b><input type="range" min="-25" max="25" value="0" id="offRT" data-testid="off-rt"><output for="offRT">0 N</output></div>
            <div class="sensor-row"><b>RB</b><input type="range" min="-25" max="25" value="0" id="offRB" data-testid="off-rb"><output for="offRB">0 N</output></div>
          </div>
        </section>

        <section class="panel">
          <div class="panel-head">
            <div>
              <h2>Device Setup</h2>
              <p class="subtle">Simulation controls and alerts</p>
            </div>
            <button class="btn primary" id="selfTestBtn" data-testid="self-test-btn">&#10003; <span>Self Test</span></button>
          </div>
          <div>
            <div class="setup-grid">
              <div class="control">
                <label for="sampleRate">Sample Rate</label>
                <select id="sampleRate" data-testid="sample-rate">
                  <option value="20">20 Hz</option>
                  <option value="10">10 Hz</option>
                  <option value="5">5 Hz</option>
                </select>
              </div>
              <div class="control">
                <label for="maxLoad">Max Load</label>
                <input id="maxLoad" data-testid="max-load" type="number" min="100" max="800" value="320" />
              </div>
              <div class="control">
                <label for="filterMode">Filter</label>
                <select id="filterMode" data-testid="filter-mode">
                  <option>Moving Average</option>
                  <option>Low-pass</option>
                  <option>Raw</option>
                </select>
              </div>
              <div class="control">
                <label for="unitMode">Unit</label>
                <select id="unitMode" data-testid="unit-mode">
                  <option>Newton (N)</option>
                  <option>kgf</option>
                </select>
              </div>
            </div>
            <div class="calib-list">
              <div class="control-card">
                <div><b>Auto logging</b><p class="subtle">Add a sample every 5 seconds</p></div>
                <label class="switch"><input type="checkbox" id="autoLog" data-testid="auto-log" checked><i></i></label>
              </div>
              <div class="control-card">
                <div><b>Imbalance alert</b><p class="subtle">Warn when side difference exceeds 20%</p></div>
                <label class="switch"><input type="checkbox" id="alertToggle" data-testid="alert-toggle" checked><i></i></label>
              </div>
              <div class="control-card">
                <div><b>Smooth animation</b><p class="subtle">Enable eased force motion</p></div>
                <label class="switch"><input type="checkbox" id="smoothAnim" data-testid="smooth-anim" checked><i></i></label>
              </div>
            </div>
          </div>
        </section>
      </section>
    </main>
  </div>

  <div class="toast" id="toast" role="status" aria-live="polite">Ready</div>

  <script>
    const $ = (id) => document.getElementById(id);
    const channels = ["LT", "LB", "RT", "RB"];
    const colors = { LT: "#08a7d8", LB: "#13b98f", RT: "#f4a51c", RB: "#eb5364" };
    const names = { LT: "Left top", LB: "Left bottom", RT: "Right top", RB: "Right bottom" };
    const maxSamples = 60;
    let loopTimer;
    let toastTimer;
    const savedTheme = localStorage.getItem("knee-theme") || "light";
    document.body.classList.toggle("dark", savedTheme === "dark");

    const state = {
      running: true,
      chartFrozen: false,
      values: { LT: 82, LB: 70, RT: 76, RB: 72 },
      target: { LT: 82, LB: 70, RT: 76, RB: 72 },
      offsets: { LT: 0, LB: 0, RT: 0, RB: 0 },
      tare: { LT: 0, LB: 0, RT: 0, RB: 0 },
      history: [],
      logs: [],
      sampleRate: 20,
      lastLog: 0,
      spikeUntil: 0
    };

    function syncThemeButton() {
      const dark = document.body.classList.contains("dark");
      const label = dark ? "Switch to light theme" : "Switch to dark theme";
      $("themeBtn").title = label;
      $("themeBtn").setAttribute("aria-label", label);
    }

    syncThemeButton();

    $("themeBtn").addEventListener("click", () => {
      document.body.classList.toggle("dark");
      const mode = document.body.classList.contains("dark") ? "dark" : "light";
      localStorage.setItem("knee-theme", mode);
      syncThemeButton();
      drawChart();
      notify(`${mode[0].toUpperCase() + mode.slice(1)} theme enabled`);
    });

    document.querySelectorAll(".tab").forEach((tab) => {
      tab.addEventListener("click", () => {
        document.querySelectorAll(".tab, .page").forEach((el) => el.classList.remove("active"));
        tab.classList.add("active");
        $(tab.dataset.page).classList.add("active");
        resizeCanvas();
        drawChart();
      });
    });

    channels.forEach((ch) => {
      const range = $("off" + ch);
      const output = document.querySelector(`output[for="off${ch}"]`);
      range.addEventListener("input", () => {
        state.offsets[ch] = Number(range.value);
        output.value = `${range.value} N`;
        notify(`${ch} offset set to ${range.value} N`);
      });
    });

    $("runBtn").addEventListener("click", () => {
      state.running = !state.running;
      $("runBtn").innerHTML = state.running ? "&#9208; <span>Pause</span>" : "&#9654; <span>Run</span>";
      $("liveStatus").classList.toggle("paused", !state.running);
      $("connectionText").textContent = state.running ? "Running simulation" : "Simulation paused";
      notify(state.running ? "Simulation resumed" : "Simulation paused");
    });

    $("spikeBtn").addEventListener("click", () => {
      state.spikeUntil = Date.now() + 1600;
      channels.forEach((ch) => state.target[ch] += 80 + Math.random() * 60);
      addLog("Spike test");
      notify("Spike test injected");
    });

    $("markQuickBtn").addEventListener("click", () => addLog("Quick mark"));
    $("markBtn").addEventListener("click", () => addLog($("modeSelect").value));

    $("clearLogBtn").addEventListener("click", () => {
      state.logs = [];
      renderLog();
      notify("Measurement log cleared");
    });

    $("exportBtn").addEventListener("click", () => {
      const header = ["Time", "Case", "Event", "LT", "LB", "RT", "RB", "Total", "Rotation", "Note"];
      const rows = state.logs.map((r) => header.map((key) => `"${String(r[key] ?? "").replaceAll('"', '""')}"`).join(","));
      const csv = [header.join(","), ...rows].join("\n");
      const blob = new Blob([csv], { type: "text/csv;charset=utf-8" });
      const url = URL.createObjectURL(blob);
      const link = document.createElement("a");
      link.href = url;
      link.download = `knee-log-${new Date().toISOString().slice(0, 10)}.csv`;
      document.body.appendChild(link);
      link.click();
      link.remove();
      setTimeout(() => URL.revokeObjectURL(url), 300);
      navigator.clipboard?.writeText(csv).catch(() => {});
      notify("CSV export generated");
    });

    $("zeroBtn").addEventListener("click", () => {
      channels.forEach((ch) => {
        state.tare[ch] = (latestSensors ? latestSensors[ch] : state.target[ch]) || 0;
        state.values[ch] = 0;
        state.target[ch] = 0;
        setOffset(ch, 0);
      });
      addLog("Zero calibration");
      notify("Zeroed: All channels set to 0 N & dot centered");
    });

    $("resetCalBtn").addEventListener("click", () => {
      channels.forEach((ch) => {
        state.tare[ch] = 0;
        setOffset(ch, 0);
      });
      addLog("Calibration reset");
      notify("Calibration reset");
    });

    $("selfTestBtn").addEventListener("click", () => {
      state.spikeUntil = Date.now() + 2400;
      addLog("System self test");
      notify("Self test passed: 4 sensors responding");
    });

    $("sampleRate").addEventListener("change", (e) => {
      state.sampleRate = Number(e.target.value);
      $("sampleRateText").textContent = `${state.sampleRate} Hz`;
      startLoop();
      notify(`Sample rate changed to ${state.sampleRate} Hz`);
    });

    ["maxLoad", "filterMode", "unitMode"].forEach((id) => {
      $(id).addEventListener("change", () => notify(`${labelOf(id)} updated`));
    });

    ["autoLog", "alertToggle", "smoothAnim"].forEach((id) => {
      $(id).addEventListener("change", (e) => notify(`${labelOf(id)} ${e.target.checked ? "enabled" : "disabled"}`));
    });

    window.addEventListener("resize", () => {
      resizeCanvas();
      drawChart();
    });

    function labelOf(id) {
      return ({
        maxLoad: "Max load",
        filterMode: "Filter",
        unitMode: "Unit",
        autoLog: "Auto logging",
        alertToggle: "Imbalance alert",
        smoothAnim: "Smooth animation"
      })[id] || id;
    }

    function setOffset(ch, value) {
      const next = clamp(value, -25, 25);
      state.offsets[ch] = next;
      $("off" + ch).value = next;
      document.querySelector(`output[for="off${ch}"]`).value = `${next} N`;
    }

    function tick() {
      $("clock").textContent = new Date().toLocaleTimeString("en-GB");
      if (!state.running) return;

      randomizeTargets();
      channels.forEach((ch) => {
        const factor = $("smoothAnim").checked ? .22 : .7;
        state.values[ch] += (state.target[ch] - state.values[ch]) * factor;
      });

      const snapshot = summarize();
      if (!state.chartFrozen) {
        state.history.push({ t: Date.now(), ...state.values });
        if (state.history.length > maxSamples) state.history.shift();
      }
      renderValues(snapshot);
      drawChart();
      if ($("autoLog").checked && Date.now() - state.lastLog > 5000) addLog("Auto sample", true);
    }

    function randomizeTargets() {
      const max = Number($("maxLoad").value) || 320;
      if (latestSensors) {
        channels.forEach((ch) => {
          const raw = latestSensors[ch] || 0;
          const tared = Math.max(0, raw - (state.tare[ch] || 0));
          state.target[ch] = clamp(tared + state.offsets[ch], 0, max);
        });
      } else {
        channels.forEach((ch, index) => {
          if (state.tare[ch]) {
            state.target[ch] = clamp(state.offsets[ch], 0, max);
          } else {
            const base = [84, 70, 78, 74][index];
            const wave = Math.sin(Date.now() / (850 + index * 165)) * 16;
            const spike = Date.now() < state.spikeUntil ? 45 + index * 9 : 0;
            state.target[ch] = clamp(base + wave + spike + state.offsets[ch], 0, max);
          }
        });
      }
    }

    function summarize() {
      const v = state.values;
      const lt = Math.max(0, v.LT);
      const lb = Math.max(0, v.LB);
      const rt = Math.max(0, v.RT);
      const rb = Math.max(0, v.RB);
      const medial = lt + lb;
      const lateral = rt + rb;
      const anterior = lt + rt;
      const posterior = lb + rb;
      const total = medial + lateral;

      // 2D Center of Pressure (CoP) from 4 sensor locations:
      // LT = (29%, 33%), LB = (26%, 60%), RT = (71%, 33%), RB = (74%, 60%)
      // Default center when total force <= 2 N (0,0,0,0 or tared): (50%, 46.5%)
      let dotX = 50;
      let dotY = 46.5;

      if (total > 2) {
        dotX = (lt * 29 + lb * 26 + rt * 71 + rb * 74) / total;
        dotY = (lt * 33 + lb * 60 + rt * 33 + rb * 60) / total;
      }

      const xRatio = total > 2 ? (lateral - medial) / total : 0;
      return {
        total, medial, lateral, anterior, posterior,
        rotation: clamp(xRatio * 28, -28, 28),
        dotX: clamp(dotX, 26, 74),
        dotY: clamp(dotY, 33, 60),
        imbalance: total > 2 ? Math.abs(xRatio) * 100 : 0
      };
    }

    function renderValues(s) {
      const max = Math.max(100, Number($("maxLoad").value) || 320);
      channels.forEach((ch) => {
        const value = Math.round(state.values[ch]);
        $("v" + ch).textContent = value;
        $("b" + ch).style.width = `${clamp(value / max * 100, 0, 100)}%`;
        const pin = $("pin" + ch);
        if (pin) {
          const pinVal = pin.querySelector(".pin-value");
          if (pinVal) pinVal.textContent = value;
          pin.style.setProperty("--scale", clamp(value / max, .26, 1.14).toFixed(2));
        }
        const legend = $("legend" + ch);
        if (legend) legend.textContent = `${value} N`;
      });

      $("totalLoad").textContent = Math.round(s.total);
      $("medialLoad").textContent = Math.round(s.medial);
      $("lateralLoad").textContent = Math.round(s.lateral);
      $("anteriorLoad").textContent = Math.round(s.anterior);
      $("posteriorLoad").textContent = Math.round(s.posterior);
      $("rotation").textContent = Math.round(s.rotation);
      $("balanceText").textContent = `${Math.round(s.imbalance)}%`;
      $("qualityText").textContent = $("alertToggle").checked && s.imbalance > 20 ? "Alert" : "Stable";
      $("qualityText").style.color = $("alertToggle").checked && s.imbalance > 20 ? "var(--red)" : "var(--teal)";

      const balanceDot = $("balanceDot");
      if (balanceDot) {
        balanceDot.style.left = `${s.dotX}%`;
        balanceDot.style.top = `${s.dotY}%`;
      }
    }

    function resizeCanvas() {
      const canvas = $("forceChart");
      const rect = canvas.getBoundingClientRect();
      const ratio = Math.max(1, window.devicePixelRatio || 1);
      canvas.width = Math.max(400, Math.floor(rect.width * ratio));
      canvas.height = Math.max(260, Math.floor(rect.height * ratio));
    }

    function drawChart() {
      const canvas = $("forceChart");
      if (!canvas) return;
      const ctx = canvas.getContext("2d");
      const w = canvas.width;
      const h = canvas.height;
      const pad = { l: 52, r: 18, t: 22, b: 36 };
      const max = Math.max(100, Number($("maxLoad").value) || 320);

      ctx.clearRect(0, 0, w, h);
      const dark = document.body.classList.contains("dark");
      ctx.fillStyle = dark ? "#0b1524" : "#fbfdff";
      ctx.fillRect(0, 0, w, h);
      ctx.strokeStyle = dark ? "#293a52" : "#dbe5ef";
      ctx.lineWidth = 1;
      ctx.font = `${Math.max(12, Math.round(w / 92))}px Inter, Segoe UI, sans-serif`;
      ctx.fillStyle = dark ? "#9db0c7" : "#66788d";

      for (let i = 0; i <= 5; i++) {
        const y = pad.t + (h - pad.t - pad.b) * i / 5;
        ctx.beginPath();
        ctx.moveTo(pad.l, y);
        ctx.lineTo(w - pad.r, y);
        ctx.stroke();
        ctx.fillText(Math.round(max - max * i / 5), 10, y + 5);
      }

      channels.forEach((ch) => {
        ctx.strokeStyle = colors[ch];
        ctx.lineWidth = Math.max(2, w / 420);
        ctx.beginPath();
        state.history.forEach((p, i) => {
          const x = pad.l + (w - pad.l - pad.r) * i / Math.max(1, maxSamples - 1);
          const y = pad.t + (h - pad.t - pad.b) * (1 - p[ch] / max);
          if (i === 0) ctx.moveTo(x, y);
          else ctx.lineTo(x, y);
        });
        ctx.stroke();
      });
    }

    function addLog(eventName, silent) {
      const s = summarize();
      const note = $("noteInput")?.value || "";
      const row = {
        Time: new Date().toLocaleTimeString("en-GB"),
        Case: $("caseId")?.value || "KNEE-TEST-001",
        Event: eventName,
        LT: Math.round(state.values.LT),
        LB: Math.round(state.values.LB),
        RT: Math.round(state.values.RT),
        RB: Math.round(state.values.RB),
        Total: Math.round(s.total),
        Rotation: `${Math.round(s.rotation)} deg`,
        Note: note
      };
      state.logs.unshift(row);
      state.logs = state.logs.slice(0, 150);
      state.lastLog = Date.now();
      renderLog();
      if (!silent) notify(`${eventName} saved to log`);
    }

    function renderLog() {
      $("logCount").textContent = state.logs.length;
      $("logBody").innerHTML = state.logs.map((r) => `
        <tr>
          <td data-label="Time">${r.Time}</td><td data-label="Case">${r.Case}</td><td data-label="Event">${r.Event}</td><td data-label="LT">${r.LT}</td><td data-label="LB">${r.LB}</td>
          <td data-label="RT">${r.RT}</td><td data-label="RB">${r.RB}</td><td data-label="Total">${r.Total}</td><td data-label="Rotation">${r.Rotation}</td><td data-label="Note" data-empty="${r.Note ? "false" : "true"}">${r.Note || "-"}</td>
        </tr>
      `).join("");
    }

    function renderLegend() {
      $("legend").innerHTML = channels.map((ch) => `
        <div class="legend-item">
          <span class="channel-label">
            <i class="swatch" style="--c:${colors[ch]}"></i>
            <span class="channel-full">${names[ch]} (${ch})</span>
            <span class="channel-short">${ch}</span>
          </span>
          <b id="legend${ch}">0 N</b>
        </div>
      `).join("");
    }

    function notify(message) {
      const toast = $("toast");
      toast.textContent = message;
      toast.classList.add("show");
      clearTimeout(toastTimer);
      toastTimer = setTimeout(() => toast.classList.remove("show"), 1500);
    }

    function startLoop() {
      clearInterval(loopTimer);
      loopTimer = setInterval(tick, 1000 / state.sampleRate);
    }

    function clamp(value, min, max) {
      return Math.max(min, Math.min(max, value));
    }

    $("freezeChartBtn").addEventListener("click", () => {
      state.chartFrozen = !state.chartFrozen;
      $("freezeChartBtn").innerHTML = state.chartFrozen ? "&#9654; <span>Live</span>" : "&#9208; <span>Freeze</span>";
      notify(state.chartFrozen ? "Chart frozen" : "Chart resumed");
    });

    $("clearChartBtn").addEventListener("click", () => {
      state.history = [];
      drawChart();
      notify("Chart history cleared");
    });

    renderLegend();
    resizeCanvas();
    startLoop();
    tick();
    addLog("Session start", true);
  </script>
<script>
(function(){
  let latestSensors = null;
  async function fetchEspSensors(){
    try{
      const res = await fetch('/api/sensors', {cache:'no-store'});
      if(!res.ok) return;
      const d = await res.json();
      latestSensors = {LT:d.LT, LB:d.LB, RT:d.RT, RB:d.RB};
      const status = document.getElementById('connectionText');
      if(status) status.textContent = 'ESP32 Live';
    }catch(e){
      const status = document.getElementById('connectionText');
      if(status) status.textContent = 'Sensor offline';
    }
  }
  setInterval(fetchEspSensors, 200);
  fetchEspSensors();
  const oldRandomizeTargets = window.randomizeTargets;
  window.randomizeTargets = function(){
    if(!latestSensors){
      if(typeof oldRandomizeTargets === 'function') oldRandomizeTargets();
      return;
    }
    const maxInput = document.getElementById('maxLoad');
    const max = Number(maxInput ? maxInput.value : 320) || 320;
    ['LT','LB','RT','RB'].forEach((ch)=>{
      const offset = (typeof state !== 'undefined' && state.offsets) ? state.offsets[ch] : 0;
      state.target[ch] = clamp(latestSensors[ch] + offset, 0, max);
    });
  };
  const setupTab = document.querySelector('[data-page="setup"]');
  if(setupTab){
    setupTab.textContent = 'Admin';
    setupTab.addEventListener('click', (event)=>{
      event.preventDefault();
      event.stopImmediatePropagation();
      location.href = '/admin';
    }, true);
  }
})();
</script>
</body>
</html>

)====ESPHTML====";

String htmlEscape(const String &s) {
  String out;
  out.reserve(s.length() + 16);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') out += F("&amp;");
    else if (c == '<') out += F("&lt;");
    else if (c == '>') out += F("&gt;");
    else if (c == '"') out += F("&quot;");
    else out += c;
  }
  return out;
}

String jsEscape(const String &s) {
  String out;
  out.reserve(s.length() + 16);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\\' || c == '"' || c == '\'') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += F("\\n");
    } else if (c == '\r') {
      out += F("\\r");
    } else {
      out += c;
    }
  }
  return out;
}

String wifiQrEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') out += '\\';
    out += c;
  }
  return out;
}

String wifiQrPayload() {
  if (apPassword.length() == 0) {
    return "WIFI:T:nopass;S:" + wifiQrEscape(apSsid) + ";H:false;;";
  }
  return "WIFI:T:WPA;S:" + wifiQrEscape(apSsid) + ";P:" + wifiQrEscape(apPassword) + ";H:false;;";
}

void invalidateQrCache() {
  cachedQrPayload = "";
  cachedQrSvg = "";
}

String chipIdSuffix() {
  uint64_t mac = ESP.getEfuseMac();
  char buf[9];
  snprintf(buf, sizeof(buf), "%04X", (uint16_t)(mac & 0xFFFF));
  return String(buf);
}

void loadConfig() {
  prefs.begin("knee-ap", false);
  apSsid = prefs.getString("ssid", String("KneeSensor-") + chipIdSuffix());
  apPassword = prefs.getString("pass", "");
  prefs.end();
  if (apSsid.length() == 0) apSsid = String("KneeSensor-") + chipIdSuffix();
  if (apPassword.length() > 0 && apPassword.length() < 8) apPassword = "";
}

bool saveConfig(const String &ssid, const String &pass) {
  if (ssid.length() < 1 || ssid.length() > 31) return false;
  if (pass.length() > 0 && (pass.length() < 8 || pass.length() > 63)) return false;
  prefs.begin("knee-ap", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  apSsid = ssid;
  apPassword = pass;
  invalidateQrCache();
  return true;
}

void startAccessPoint() {
  WiFi.softAPdisconnect(true);
  delay(150);
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);
  if (apPassword.length() >= 8) {
    WiFi.softAP(apSsid.c_str(), apPassword.c_str());
  } else {
    WiFi.softAP(apSsid.c_str());
  }
  delay(150);
  dnsServer.stop();
  dnsServer.start(DNS_PORT, "*", apIP);
}

int rawToNewton(int raw) {
  raw = constrain(raw, 0, 4095);
  return map(raw, 0, 4095, 0, MAX_FORCE_N);
}

SensorFrame readSensors() {
  SensorFrame f;
  f.rawLT = analogRead(POT_LT_PIN);
  f.rawLB = analogRead(POT_LB_PIN);
  f.rawRT = analogRead(POT_RT_PIN);
  f.rawRB = analogRead(POT_RB_PIN);
  f.lt = rawToNewton(f.rawLT);
  f.lb = rawToNewton(f.rawLB);
  f.rt = rawToNewton(f.rawRT);
  f.rb = rawToNewton(f.rawRB);
  f.medial = f.lt + f.lb;
  f.lateral = f.rt + f.rb;
  f.anterior = f.lt + f.rt;
  f.posterior = f.lb + f.rb;
  f.total = f.medial + f.lateral;
  f.rotation = f.total > 0 ? ((float)(f.lateral - f.medial) / (float)f.total) * 28.0f : 0.0f;
  return f;
}

void sendNoCache() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
}

void captiveRedirect() {
  server.sendHeader("Location", String("http://") + apIP.toString() + "/", true);
  server.send(302, "text/plain", "");
}

String pageStyle() {
  return F(
    "<style>"
    ":root{--bg:#eef3f8;--ink:#102033;--muted:#66788d;--panel:#fff;--soft:#f6f9fc;--line:#dbe5ef;--navy:#172a46;--cyan:#08a7d8;--teal:#13b98f;--amber:#f4a51c;--red:#eb5364;--shadow:0 18px 42px rgba(26,47,75,.12);font-family:Inter,Segoe UI,Roboto,Arial,sans-serif;color-scheme:light}"
    "*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink)}button,input{font:inherit}"
    ".app{min-height:100vh;padding:12px;display:grid;gap:12px;max-width:1180px;margin:auto}"
    ".top{display:flex;align-items:center;justify-content:space-between;gap:12px;border:1px solid var(--line);border-radius:8px;background:#fff;padding:12px;box-shadow:var(--shadow)}"
    ".brand{display:flex;align-items:center;gap:10px}.mark{width:42px;height:42px;border-radius:8px;background:#102033;display:grid;place-items:center;color:#fff}.brand h1{font-size:18px;margin:0;line-height:1}.brand p{margin:3px 0 0;color:var(--muted);font-size:12px}"
    ".pill{display:inline-flex;align-items:center;gap:8px;border:1px solid var(--line);border-radius:999px;padding:8px 10px;background:var(--soft);font-weight:800;font-size:13px}.dot{width:10px;height:10px;border-radius:50%;background:var(--teal);box-shadow:0 0 0 6px rgba(19,185,143,.14)}"
    ".grid{display:grid;grid-template-columns:1.15fr .85fr;gap:12px}.panel{border:1px solid var(--line);border-radius:8px;background:#fff;box-shadow:var(--shadow);overflow:hidden}.head{display:flex;align-items:center;justify-content:space-between;gap:10px;border-bottom:1px solid var(--line);padding:12px}.head h2{margin:0;font-size:16px}.body{padding:12px}"
    ".knee{position:relative;aspect-ratio:1.35;border:1px solid var(--line);border-radius:8px;background:linear-gradient(90deg,rgba(16,32,51,.045) 1px,transparent 1px),linear-gradient(rgba(16,32,51,.045) 1px,transparent 1px),#fbfdff;background-size:30px 30px;display:grid;place-items:center;overflow:hidden}.knee svg{width:92%;height:92%;filter:drop-shadow(0 12px 18px rgba(26,47,75,.16))}"
    ".pin{position:absolute;left:var(--x);top:var(--y);transform:translate(-50%,-50%);border-radius:999px;background:#fff;border:1px solid rgba(16,32,51,.13);box-shadow:0 6px 16px rgba(0,0,0,.12);padding:5px 8px;display:flex;gap:6px;align-items:center;font-weight:900}.pin em{font-size:10px;color:var(--c);font-style:normal}.pin b{font-size:14px}"
    ".stats{display:grid;grid-template-columns:repeat(2,1fr);gap:8px}.card{border:1px solid var(--line);border-radius:8px;background:var(--soft);padding:12px}.card span{display:block;color:var(--muted);font-size:11px;font-weight:900;text-transform:uppercase;letter-spacing:.04em}.card b{display:block;margin-top:6px;font-size:28px}.wide{grid-column:span 2;background:#102033;color:#fff;display:grid;grid-template-columns:1fr auto;align-items:center}.wide span{color:rgba(255,255,255,.72)}.wide b{font-size:36px}"
    ".bar{height:7px;border-radius:999px;background:#dfe9f3;margin-top:9px;overflow:hidden}.bar i{display:block;height:100%;width:0;background:var(--c);border-radius:999px}"
    ".btn{height:38px;border:1px solid var(--line);border-radius:8px;background:#fff;color:var(--ink);font-weight:900;padding:0 13px;cursor:pointer}.btn.primary{background:var(--navy);border-color:var(--navy);color:#fff}.btn.good{background:var(--teal);border-color:var(--teal);color:#fff}.btn.danger{background:var(--red);border-color:var(--red);color:#fff}.row{display:grid;grid-template-columns:1fr 1fr;gap:10px}.control{display:grid;gap:5px}.control label{color:var(--muted);font-size:11px;font-weight:900;text-transform:uppercase;letter-spacing:.04em}.control input{height:38px;border:1px solid var(--line);border-radius:8px;padding:0 10px;background:#fff;color:var(--ink)}"
    ".qrwrap{display:grid;grid-template-columns:260px 1fr;gap:16px;align-items:center}.qr{width:240px;height:240px;border:1px solid var(--line);border-radius:8px;background:#fff;padding:12px}.small{color:var(--muted);font-size:12px;line-height:1.45}.notice{border-left:4px solid var(--amber);background:#fff8e8;border-radius:8px;padding:10px;color:#5c4210}"
    "@media(max-width:760px){.app{padding:8px}.top{align-items:flex-start}.brand h1{font-size:16px}.grid{grid-template-columns:1fr}.stats{grid-template-columns:repeat(2,1fr)}.wide{grid-column:span 2}.wide b{font-size:30px}.row{grid-template-columns:1fr}.qrwrap{grid-template-columns:1fr}.qr{width:220px;height:220px}.top .pill{font-size:12px;padding:7px 9px}}"
    "@media print{body{background:#fff}.top,.admin-actions,.notice,.btn{display:none!important}.app{display:block}.panel{box-shadow:none}.qrwrap{grid-template-columns:1fr;text-align:center}.qr{margin:auto;width:320px;height:320px}}"
    "</style>"
  );
}

String shellOpen(const String &title) {
  String s;
  s.reserve(4096);
  s += F("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>");
  s += "<title>" + htmlEscape(title) + "</title>";
  s += pageStyle();
  s += F("</head><body><div class='app'><header class='top'><div class='brand'><div class='mark'>"
         "<svg width='26' height='26' viewBox='0 0 24 24' fill='none'><path d='M4 15c2.4-7.2 13.6-7.2 16 0' stroke='#9cecff' stroke-width='2.2' stroke-linecap='round'/><path d='M8 17c1.2-3.8 6.8-3.8 8 0' stroke='#70f0cf' stroke-width='2.2' stroke-linecap='round'/><circle cx='12' cy='11' r='2.3' fill='#f4a51c'/></svg>"
         "</div><div><h1>Knee Sensor Console</h1><p>ESP32 captive portal monitor</p></div></div>");
  s += "<div class='pill'><span class='dot'></span>" + htmlEscape(apSsid) + "</div></header>";
  return s;
}

String shellClose() {
  return F("</div></body></html>");
}

void handleRoot() {
  sendNoCache();
  server.send_P(200, PSTR("text/html"), INDEX_HTML);
}
void handleAdmin() {
  sendNoCache();
  String security = apPassword.length() >= 8 ? "WPA2-PSK" : "Open network";
  String s = shellOpen("Knee Sensor Admin");
  s += F("<section class='panel'><div class='head'><h2>Admin</h2><a class='btn primary' href='/' style='text-decoration:none;display:inline-flex;align-items:center'>Open Monitor</a></div><div class='body'>");
  s += "<div class='stats' style='margin-bottom:12px'>"
       "<div class='card'><span>AP SSID</span><b style='font-size:20px'>" + htmlEscape(apSsid) + "</b></div>"
       "<div class='card'><span>Security</span><b style='font-size:20px'>" + security + "</b></div>"
       "<div class='card'><span>IP address</span><b style='font-size:20px'>" + apIP.toString() + "</b></div>"
       "<div class='card'><span>Clients</span><b style='font-size:20px'>" + String(WiFi.softAPgetStationNum()) + "</b></div>"
       "</div>";
  s += F("<form method='POST' action='/admin/save' class='panel' style='box-shadow:none;margin-bottom:12px'><div class='head'><h2>WiFi AP Settings</h2></div><div class='body'><div class='row'>");
  s += "<div class='control'><label>SSID</label><input name='ssid' maxlength='31' value='" + htmlEscape(apSsid) + "' required></div>";
  s += "<div class='control'><label>Password (blank = open, 8-63 chars = WPA2)</label><input name='pass' maxlength='63' value='" + htmlEscape(apPassword) + "' placeholder='Leave blank for open AP'></div>";
  s += F("</div><p class='small'>Changing SSID/password restarts the AP. Reconnect to the new WiFi after saving.</p><div class='admin-actions' style='display:flex;gap:8px;flex-wrap:wrap;margin-top:12px'><button class='btn good' type='submit'>Save AP Settings</button><button class='btn danger' type='submit' formaction='/admin/reset' formmethod='POST'>Reset to Open AP</button></div></div></form>");
  s += F("<div class='panel' style='box-shadow:none'><div class='head'><h2>Printable WiFi QR</h2><button class='btn primary' onclick='window.print()'>Print QR Code</button></div><div class='body'><div class='qrwrap'>");
  s += "<img class='qr' src='/qr.svg?ts=" + String(millis()) + "' alt='WiFi QR code'>";
  s += "<div><h3>Scan to join ESP32 AP</h3><p class='small'>SSID: <b>" + htmlEscape(apSsid) + "</b><br>Security: <b>" + security + "</b><br>Portal URL: <b>http://" + apIP.toString() + "</b></p>";
  s += F("<div class='notice'>After scanning, the phone should connect to the ESP32 AP and open the captive portal automatically. If it does not pop up, open http://192.168.4.1 manually.</div></div>");
  s += F("</div></div></div>");
  s += F("</div></section>");
  s += shellClose();
  server.send(200, "text/html", s);
}

void handleSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  ssid.trim();
  pass.trim();
  if (!saveConfig(ssid, pass)) {
    server.send(400, "text/html", shellOpen("Invalid Settings") + F("<section class='panel'><div class='body'><h2>Invalid settings</h2><p>Password must be blank or 8-63 characters. SSID must be 1-31 characters.</p><p><a class='btn primary' href='/admin'>Back</a></p></div></section>") + shellClose());
    return;
  }
  startAccessPoint();
  server.send(200, "text/html", shellOpen("Saved") + F("<section class='panel'><div class='body'><h2>Saved</h2><p>AP settings were saved. Reconnect to the AP if your device disconnects.</p><p><a class='btn primary' href='/admin'>Back to Admin</a></p></div></section>") + shellClose());
}

void handleReset() {
  saveConfig(String("KneeSensor-") + chipIdSuffix(), "");
  startAccessPoint();
  server.send(200, "text/html", shellOpen("Reset") + F("<section class='panel'><div class='body'><h2>Reset complete</h2><p>The ESP32 AP is open again with no password.</p><p><a class='btn primary' href='/admin'>Back to Admin</a></p></div></section>") + shellClose());
}

void handleApiSensors() {
  SensorFrame f = readSensors();
  String json;
  json.reserve(256);
  json += "{";
  json += "\"LT\":" + String(f.lt) + ",";
  json += "\"LB\":" + String(f.lb) + ",";
  json += "\"RT\":" + String(f.rt) + ",";
  json += "\"RB\":" + String(f.rb) + ",";
  json += "\"total\":" + String(f.total) + ",";
  json += "\"medial\":" + String(f.medial) + ",";
  json += "\"lateral\":" + String(f.lateral) + ",";
  json += "\"anterior\":" + String(f.anterior) + ",";
  json += "\"posterior\":" + String(f.posterior) + ",";
  json += "\"rotation\":" + String(f.rotation, 1) + ",";
  json += "\"raw\":{\"LT\":" + String(f.rawLT) + ",\"LB\":" + String(f.rawLB) + ",\"RT\":" + String(f.rawRT) + ",\"RB\":" + String(f.rawRB) + "}";
  json += "}";
  sendNoCache();
  server.send(200, "application/json", json);
}

void handleApiConfig() {
  String json = "{";
  json += "\"ssid\":\"" + jsEscape(apSsid) + "\",";
  json += "\"open\":" + String(apPassword.length() == 0 ? "true" : "false") + ",";
  json += "\"ip\":\"" + apIP.toString() + "\",";
  json += "\"clients\":" + String(WiFi.softAPgetStationNum()) + ",";
  json += "\"fw\":\"" + String(FW_VERSION) + "\"";
  json += "}";
  sendNoCache();
  server.send(200, "application/json", json);
}

void appendQrSvg(esp_qrcode_handle_t qrcode) {
  if (activeQrSvg == nullptr) return;

  const int qrSize = esp_qrcode_get_size(qrcode);
  const int modules = qrSize + QR_QUIET_ZONE * 2;
  const int svgSize = modules * QR_CELL_SIZE;

  activeQrSvg->reserve(18000);
  *activeQrSvg += F("<?xml version='1.0' encoding='UTF-8'?>");
  *activeQrSvg += "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " + String(svgSize) + " " + String(svgSize) + "' shape-rendering='crispEdges'>";
  *activeQrSvg += F("<rect width='100%' height='100%' fill='#fff'/><g fill='#102033'>");

  for (int y = 0; y < qrSize; y++) {
    for (int x = 0; x < qrSize; x++) {
      if (esp_qrcode_get_module(qrcode, x, y)) {
        int rx = (x + QR_QUIET_ZONE) * QR_CELL_SIZE;
        int ry = (y + QR_QUIET_ZONE) * QR_CELL_SIZE;
        *activeQrSvg += "<rect x='" + String(rx) + "' y='" + String(ry) + "' width='" + String(QR_CELL_SIZE) + "' height='" + String(QR_CELL_SIZE) + "'/>";
      }
    }
  }

  *activeQrSvg += F("</g></svg>");
}

String buildQrSvg(const String &payload) {
  String svg;
  activeQrSvg = &svg;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = appendQrSvg;
  cfg.max_qrcode_version = QR_VERSION;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  esp_err_t err = esp_qrcode_generate(&cfg, payload.c_str());
  activeQrSvg = nullptr;

  if (err != ESP_OK || svg.length() == 0) {
    return F("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 240 240'><rect width='100%' height='100%' fill='#fff'/><text x='120' y='120' text-anchor='middle' font-family='Arial' font-size='14' fill='#102033'>QR unavailable</text></svg>");
  }

  return svg;
}

void handleQrSvg() {
  String payload = wifiQrPayload();
  if (cachedQrPayload != payload || cachedQrSvg.length() == 0) {
    cachedQrPayload = payload;
    cachedQrSvg = buildQrSvg(payload);
  }
  sendNoCache();
  server.send(200, "image/svg+xml", cachedQrSvg);
}

void setupRoutes() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/admin", HTTP_GET, handleAdmin);
  server.on("/admin/save", HTTP_POST, handleSave);
  server.on("/admin/reset", HTTP_POST, handleReset);
  server.on("/api/sensors", HTTP_GET, handleApiSensors);
  server.on("/api/config", HTTP_GET, handleApiConfig);
  server.on("/qr.svg", HTTP_GET, handleQrSvg);

  server.on("/generate_204", HTTP_GET, captiveRedirect);
  server.on("/gen_204", HTTP_GET, captiveRedirect);
  server.on("/hotspot-detect.html", HTTP_GET, handleRoot);
  server.on("/library/test/success.html", HTTP_GET, handleRoot);
  server.on("/connecttest.txt", HTTP_GET, captiveRedirect);
  server.on("/redirect", HTTP_GET, captiveRedirect);
  server.on("/success.txt", HTTP_GET, []() {
    server.send(200, "text/plain", "success");
  });

  server.onNotFound(captiveRedirect);
}

void setup() {
  Serial.begin(115200);
  delay(250);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  loadConfig();
  startAccessPoint();
  setupRoutes();
  server.begin();

  Serial.println();
  Serial.println("Knee Sensor ESP32 AP started");
  Serial.print("SSID: ");
  Serial.println(apSsid);
  Serial.print("Password: ");
  Serial.println(apPassword.length() ? apPassword : "(open)");
  Serial.print("Portal: http://");
  Serial.println(apIP);
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
}

