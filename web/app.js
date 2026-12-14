"use strict";

const $ = id => document.getElementById(id);
const tr = (en, de) => $("language").value === "de" ? de : en;
const element = (tag, text) => {
    const node = document.createElement(tag);
    if (text !== undefined) node.textContent = text;
    return node;
};
const fields = form => form.elements;
const stamp = value => value ? new Date(value * 1000).toLocaleString($("language").value) : "—";
const pages = ["dashboard", "network", "scale", "users", "history", "system"];
const bodyMetrics = [
    ["fat_percent", "%", "Fat", "Fett"], ["water_percent", "%", "Water", "Wasser"],
    ["muscle_percent", "%", "Muscle", "Muskeln"], ["bone_kg", "kg", "Bone", "Knochen"],
    ["bmr_kcal", "kcal", "Basal metabolism", "Grundumsatz"], ["bmi", "", "BMI", "BMI"]
];
const statuses = {
    scanning: ["Scanning", "Suche läuft"], connected: ["Connected", "Verbunden"],
    connecting: ["Connecting", "Verbindungsaufbau"], gatt_error: ["GATT error", "GATT-Fehler"],
    paused: ["Paused", "Pausiert"], received: ["Received", "Empfangen"],
    no_current_record: ["No current reading", "Keine aktuelle Messung"],
    waiting: ["Waiting", "Wartet"], waiting_for_time: ["Waiting for clock", "Wartet auf Uhrzeit"],
    stored: ["Stored", "Gespeichert"], duplicate: ["Already stored", "Bereits gespeichert"],
    queue_full: ["Storage full", "Speicher voll"], storage_error: ["Storage error", "Speicherfehler"],
    unassigned: ["Unassigned", "Nicht zugeordnet"], local: ["Local", "Nur lokal"],
    sending: ["Sending", "Wird übertragen"], sent: ["Sent", "Übertragen"],
    pending: ["Pending", "Ausstehend"], rejected: ["Rejected", "Abgewiesen"],
    uncertain: ["Delivery uncertain", "Übertragung unklar"],
    authentication_required: ["Sign in to continue", "Bitte erneut anmelden"],
    confirmation_required: ["Confirmation required", "Bestätigung erforderlich"],
    token_required: ["Save a token first", "Zuerst einen Token speichern"],
    network_or_clock_unavailable: ["Wi-Fi or clock unavailable", "WLAN oder Uhrzeit fehlt"],
    idle: ["Ready", "Bereit"], checking: ["Checking GitHub", "GitHub wird abgefragt"],
    available: ["Update available", "Update verfügbar"], uploading: ["Uploading", "Upload läuft"],
    downloading: ["Downloading", "Download läuft"], restarting: ["Restarting", "Neustart läuft"],
    invalid_signed_manifest: ["Invalid signed package", "Signiertes Paket ungültig"],
    release_trust_not_configured: ["Release key or repository missing", "Release-Schlüssel oder Repository fehlt"],
    no_compatible_signed_update: ["No compatible signed update", "Kein kompatibles signiertes Update"]
};
const status = key => statuses[key] ? tr(...statuses[key]) : String(key ?? "—").replaceAll("_", " ");
const networkFields = ["ssid", "hostname", "ntp", "timezone", "ip", "gateway", "subnet", "dns"];
const profileMetrics = ["fat", "water", "muscle", "bone"];
let profiles = [];
let page = "";
let offsets = [0];
let nextOffset;
let checkedVersion = "";

async function request(path, data) {
    const options = {headers: {"X-OSB-Client": "local-v1"}, credentials: "same-origin"};
    if (data !== undefined) {
        options.method = "POST";
        options.headers["Content-Type"] = "application/json";
        options.body = JSON.stringify(data);
    }
    const response = await fetch("/api/v1/" + path, options);
    const result = await response.json();
    if (!response.ok) throw new Error(result.error || response.status);
    return result;
}

function notice(message, error = false) {
    $("notice").textContent = message;
    $("notice").hidden = false;
    $("notice").toggleAttribute("data-error", error);
}

function safe(callback) {
    return async event => {
        if (event) event.preventDefault();
        try { await callback(event); }
        catch (error) { notice(status(error.message), true); }
    };
}

function button(id, callback) {
    $(id).addEventListener("click", safe(callback));
}

function definitions(id, rows) {
    $(id).replaceChildren(...rows.flatMap(([label, value]) => [
        element("dt", label), element("dd", value ?? "—")
    ]));
}

function metrics(record) {
    return bodyMetrics.filter(([key]) => record[key] !== undefined)
        .map(([key, unit, en, de]) => [tr(en, de), `${record[key].toLocaleString($("language").value)} ${unit}`.trim()]);
}

function codeText(code) {
    if (code === 401 || code === 403) return tr("Token invalid, expired or unauthorized", "Token ungültig, abgelaufen oder ohne Berechtigung");
    if (code === 429) return tr("Rate limit", "Anfragelimit");
    if (code === -1) return tr("Connection or TLS failed", "Verbindung oder TLS fehlgeschlagen");
    return code > 0 ? `HTTP ${code}` : "—";
}

async function dashboard() {
    const data = await request("status");
    if (page !== "dashboard") return;
    const record = data.latest;
    $("weight").textContent = record ? `${record.weight_kg.toLocaleString($("language").value)} kg` : "—";
    $("reading-subtitle").textContent = record ? [stamp(record.time), record.name || status(record.state)].join(" · ") : "";
    definitions("latest", record ? metrics(record) : []);
    definitions("dashboard-status", [
        ["Bluetooth", status(data.ble)], [tr("Capture", "Speicherung"), status(data.capture)],
        ["Wi-Fi", data.network.connected ? `${data.network.ip} · ${data.network.rssi} dBm` : tr("Disconnected", "Getrennt")],
        ["RUNALYZE", codeText(data.exports.last_http_status)],
        [tr("Last export", "Letzter Export"), stamp(data.exports.last_success)],
        [tr("Pending", "Ausstehend"), data.exports.pending], [tr("Failed or uncertain", "Fehlgeschlagen oder unklar"), data.exports.failed],
        ["Firmware", data.system.version], [tr("Uptime", "Laufzeit"), `${Math.floor(data.system.uptime_seconds / 60)} min`]
    ]);
}

async function loadNetwork() {
    const config = await request("config");
    const form = fields($("network-form"));
    for (const key of networkFields) form[key].value = config[key] || "";
    form.queue_limit.value = config.queue_limit;
    form.wifi_password.placeholder = config.has_wifi_password ? tr("Saved", "Gespeichert") : "";
}

async function scanWifi() {
    await request("network/scan", {});
    let result;
    for (let i = 0; i < 10; i += 1) {
        await new Promise(resolve => setTimeout(resolve, 750));
        result = await request("network/scan");
        if (!result.scanning) break;
    }
    $("wifi-results").replaceChildren(...result.items.filter(item => item.ssid).map(item => {
        const node = element("li");
        const pick = element("button", `${item.ssid} · ${item.rssi} dBm`);
        pick.className = "secondary";
        pick.type = "button";
        pick.addEventListener("click", () => { fields($("network-form")).ssid.value = item.ssid; });
        node.append(pick);
        return node;
    }));
}

async function refreshScale() {
    const data = await request("scales");
    $("ble-state").textContent = status(data.status);
    $("ble-results").replaceChildren(...data.items.map(device => {
        const row = element("li");
        const pick = element("button", [device.name, device.mac, `${device.rssi} dBm`].filter(Boolean).join(" · "));
        pick.type = "button";
        pick.className = "secondary";
        pick.addEventListener("click", () => { fields($("scale-form")).scale.value = device.mac; });
        row.append(pick);
        return row;
    }));
}

function options(select, initial, items, selected) {
    const first = element("option", initial[1]);
    first.value = initial[0];
    select.replaceChildren(first, ...items.map(item => {
        const option = element("option", item.name);
        option.value = item.id;
        return option;
    }));
    select.value = String(selected);
    if (select.selectedIndex < 0) select.selectedIndex = 0;
}

async function loadProfiles() {
    profiles = (await request("users")).items;
    options($("user-select"), [0, tr("New user", "Neuer Benutzer")], profiles, $("user-select").value);
    options($("filter"), ["", tr("All users", "Alle Benutzer")], profiles, $("filter").value);
}

function showProfile() {
    const user = profiles.find(item => item.id === Number($("user-select").value));
    const form = fields($("user-form"));
    form.name.value = user?.name || "";
    form.scale_user.value = user?.scale_user || 0;
    form.min.value = (user?.min_centi_kg || 0) / 100;
    form.max.value = (user?.max_centi_kg || 0) / 100;
    form.last.value = (user?.last_centi_kg || 0) / 100;
    form.height_cm.value = user?.height_cm || 0;
    form.enabled.checked = user?.enabled ?? true;
    form.export.checked = user?.export ?? false;
    form.token.value = "";
    form.token.placeholder = user?.has_token ? tr("Saved", "Gespeichert") : "";
    profileMetrics.forEach((key, index) => { form[key].checked = Boolean((user?.metrics ?? 15) & (1 << index)); });
    $("user-delete").disabled = !user;
    $("token-clear").disabled = !user?.has_token;
    $("runalyze-test").disabled = !user?.has_token;
}

async function history() {
    const filter = $("filter").value;
    const query = new URLSearchParams({offset: offsets.at(-1)});
    if (filter) query.set("owner", filter);
    const data = await request("measurements?" + query);
    nextOffset = data.next;
    $("previous").disabled = offsets.length === 1;
    $("next").disabled = nextOffset === undefined;
    $("measurements").replaceChildren(...data.items.map(record => {
        const row = element("li");
        row.append(element("strong", `${record.weight_kg.toLocaleString($("language").value)} kg · ${stamp(record.time)}`));
        row.append(element("span", [record.name, record.on_hold ? tr("On hold", "Zur Prüfung") : status(record.state),
            record.http_status ? codeText(record.http_status) : ""].filter(Boolean).join(" · ")));
        const values = metrics(record).map(([label, value]) => `${label} ${value}`);
        if (values.length) row.append(element("span", values.join(" · ")));
        if (!["sent", "sending"].includes(record.state)) {
            const owner = element("select");
            options(owner, [0, tr("Local only", "Nur lokal")], profiles.filter(user => user.enabled), record.owner);
            const label = element("label", tr("Assign to", "Zuordnen zu"));
            label.append(owner);
            const save = element("button", tr("Assign", "Zuordnen"));
            save.className = "secondary";
            const retry = element("button", tr("Retry export", "Export wiederholen"));
            retry.className = "secondary";
            const actions = element("div");
            actions.className = "actions";
            actions.append(save);
            if (record.owner) actions.append(retry);
            const change = endpoint => safe(async () => {
                const uncertain = record.state === "uncertain";
                if (uncertain && !confirm(tr("RUNALYZE may already have this measurement. Continue?",
                    "RUNALYZE könnte diese Messung bereits gespeichert haben. Fortfahren?"))) return;
                await request(endpoint, {slot: record.slot, stamp: record.stamp, owner: Number(owner.value),
                    confirm_possible_duplicate: uncertain});
                await history();
            });
            save.addEventListener("click", change("measurements/assign"));
            retry.addEventListener("click", change("measurements/retry"));
            row.append(label, actions);
        }
        return row;
    }));
}

async function refreshLogs() {
    const logs = await request("logs");
    $("diagnostic-logs").replaceChildren(...logs.events.slice(-8).reverse().map(event =>
        element("li", [`${event.uptime}s`, event.component, status(event.event), event.code].filter(Boolean).join(" · "))));
}

async function systemInfo() {
    const data = await request("system/info");
    definitions("system-info", [
        ["Firmware", data.version], ["Git", data.commit], ["Build", data.build_time],
        [tr("Target", "Ziel"), data.variant], ["Chip", data.chip],
        ["Flash", `${data.flash_bytes / 1048576} MiB`], ["Heap", `${data.free_heap} B`],
        [tr("Lowest free heap", "Minimaler freier Heap"), `${data.min_free_heap} B`],
        [tr("Partition", "Partition"), data.partition],
        [tr("Stored records", "Gespeicherte Messungen"), `${data.nvs_records} / ${data.queue_limit}`],
        [tr("Damaged records", "Beschädigte Datensätze"), data.damaged_records]
    ]);
    fields($("diagnostics-form")).log_level.value = (await request("config")).log_level;
    await refreshLogs();
    await otaState();
}

async function otaState() {
    const data = await request("ota/status");
    checkedVersion = data.status === "available" ? data.version : "";
    $("ota-install").hidden = !checkedVersion;
    $("ota-check").disabled = !data.signature_key_configured || !data.github_configured;
    $("ota-upload").hidden = !data.signature_key_configured;
    $("ota-state").textContent = data.signature_key_configured ? [status(data.status), data.version].filter(Boolean).join(" · ")
        : tr("No release verification key configured", "Kein Release-Prüfschlüssel konfiguriert");
    $("release-notes").hidden = !data.notes;
    $("release-notes").textContent = data.notes || "";
    if (data.status === "downloading") {
        $("progress").hidden = false;
        $("progress").value = data.progress;
    }
}

async function navigate() {
    const destination = location.hash.slice(1);
    const nextPage = pages.includes(destination) ? destination : "dashboard";
    if (page !== nextPage) $("notice").hidden = true;
    page = nextPage;
    pages.forEach(key => { $(key).hidden = key !== page; });
    document.querySelectorAll("nav a").forEach(link => {
        if (link.hash === "#" + page) link.setAttribute("aria-current", "page");
        else link.removeAttribute("aria-current");
    });
    if (page === "dashboard") await dashboard();
    if (page === "network") await loadNetwork();
    if (page === "scale") {
        const config = await request("config");
        fields($("scale-form")).scale.value = config.scale;
        fields($("scale-form")).history.checked = config.history;
        await refreshScale();
    }
    if (page === "users") { await loadProfiles(); showProfile(); }
    if (page === "history") { offsets = [0]; await loadProfiles(); await history(); }
    if (page === "system") await systemInfo();
}

function saveDownload(name, data) {
    const url = URL.createObjectURL(new Blob([JSON.stringify(data, null, 2) + "\n"], {type: "application/json"}));
    const link = element("a");
    link.href = url;
    link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

$("network-form").addEventListener("submit", safe(async () => {
    const form = fields($("network-form"));
    const data = Object.fromEntries(networkFields.map(key => [key, form[key].value.trim()]));
    data.ssid = form.ssid.value;
    data.queue_limit = Number(form.queue_limit.value);
    if (form.ap_password.value) data.ap_password = form.ap_password.value;
    if (form.wifi_password.value) data.wifi_password = form.wifi_password.value;
    await request("config", data);
    form.wifi_password.value = "";
    form.ap_password.value = "";
    notice(tr("Saved. If the access point closes, reconnect from your Wi-Fi network.",
        "Gespeichert. Sobald sich der Access-Point schließt, aus dem eigenen WLAN erneut verbinden."));
}));
button("wifi-scan", scanWifi);
button("wifi-clear", async () => {
    if (confirm(tr("Clear the saved Wi-Fi password?", "Gespeichertes WLAN-Passwort löschen?"))) {
        await request("config", {wifi_password: ""});
        await loadNetwork();
    }
});
$("scale-form").addEventListener("submit", safe(async () => {
    const form = fields($("scale-form"));
    await request("config", {scale: form.scale.value.trim().toLowerCase(), history: form.history.checked});
    notice(tr("Scale saved", "Waage gespeichert"));
}));
button("ble-start", async () => { await request("bluetooth/scan", {enabled: true}); await refreshScale(); });
button("ble-stop", async () => { await request("bluetooth/scan", {enabled: false}); await refreshScale(); });
button("ble-results-refresh", refreshScale);
$("user-select").addEventListener("change", showProfile);
$("user-form").addEventListener("submit", safe(async () => {
    const form = fields($("user-form"));
    const data = {
        id: Number($("user-select").value), name: form.name.value, enabled: form.enabled.checked,
        scale_user: Number(form.scale_user.value), min_centi_kg: Math.round(form.min.value * 100),
        max_centi_kg: Math.round(form.max.value * 100), last_centi_kg: Math.round(form.last.value * 100),
        height_cm: Number(form.height_cm.value), export: form.export.checked,
        metrics: profileMetrics.reduce((mask, key, index) => mask | (form[key].checked ? (1 << index) : 0), 0)
    };
    if (form.token.value) data.token = form.token.value;
    await request("users", data);
    await loadProfiles();
    showProfile();
    notice(tr("Profile saved", "Profil gespeichert"));
}));
button("user-delete", async () => {
    if (!confirm(tr("Delete this user?", "Diesen Benutzer löschen?"))) return;
    await request("users/delete", {id: Number($("user-select").value)});
    await loadProfiles();
    showProfile();
});
button("token-clear", async () => {
    if (!confirm(tr("Remove this token and disable exports?", "Token entfernen und Exporte deaktivieren?"))) return;
    await request("users", {id: Number($("user-select").value), token: "", export: false});
    await loadProfiles();
    showProfile();
});
button("runalyze-test", async () => {
    await request("runalyze/test", {id: Number($("user-select").value)});
    for (let i = 0; i < 15; i += 1) {
        await new Promise(resolve => setTimeout(resolve, 1000));
        const result = await request("exports/status");
        if (result.ping_status !== -2) { notice(codeText(result.ping_status), result.ping_status !== 200); return; }
    }
    notice(tr("Test queued", "Test vorgemerkt"));
});
$("filter").addEventListener("change", safe(async () => { offsets = [0]; await history(); }));
button("previous", async () => { if (offsets.length > 1) offsets.pop(); await history(); });
button("next", async () => { if (nextOffset !== undefined) offsets.push(nextOffset); await history(); });
$("diagnostics-form").addEventListener("submit", safe(async () => {
    await request("config", {log_level: Number(fields($("diagnostics-form")).log_level.value)});
    notice(tr("Log level saved", "Log-Level gespeichert"));
}));
button("refresh-logs", refreshLogs);
button("download-logs", async () => saveDownload("openscalebridge-diagnostics.json", await request("logs")));
button("backup", async () => saveDownload("openscalebridge.json", await request("config/backup")));
$("restore").addEventListener("change", safe(async () => {
    const file = $("restore").files[0];
    if (!file || file.size > 4096) throw new Error("invalid_configuration");
    if (confirm(tr("Restore settings and replace profiles with local-only copies?", "Einstellungen wiederherstellen und Profile durch lokale Kopien ersetzen?"))) {
        await request("config/restore", JSON.parse(await file.text()));
        notice(tr("Settings restored", "Einstellungen wiederhergestellt"));
    }
    $("restore").value = "";
}));
$("admin-form").addEventListener("submit", safe(async () => {
    const form = fields($("admin-form"));
    await request("system/admin", {password: form.password.value});
    form.password.value = "";
    notice(tr("Passphrase changed. Sign in again.", "Passphrase geändert. Bitte erneut anmelden."));
}));
button("restart", async () => {
    await request("system/restart", {});
    notice(status("restarting"));
});
button("reset", async () => {
    if (confirm(tr("Erase settings and all measurements?", "Alle Einstellungen und Messwerte löschen?"))) {
        await request("system/reset", {confirm: "factory-reset"});
        notice(status("restarting"));
    }
});
button("ota-check", async () => { await request("ota/check", {}); await otaState(); });
button("ota-install", async () => {
    if (checkedVersion && confirm(tr("Install the displayed update and restart?", "Angezeigtes Update installieren und neu starten?"))) {
        await request("ota/install", {version: checkedVersion});
        await otaState();
    }
});
$("ota-upload").addEventListener("submit", safe(async () => {
    const file = fields($("ota-upload")).image.files[0];
    if (!file || !confirm(tr("Upload this signed firmware and restart?", "Signierte Firmware hochladen und neu starten?"))) return;
    $("progress").hidden = false;
    $("progress").value = 0;
    await new Promise((resolve, reject) => {
        const upload = new XMLHttpRequest();
        upload.open("POST", "/api/v1/ota/upload");
        upload.setRequestHeader("X-OSB-Client", "local-v1");
        upload.timeout = 270000;
        upload.upload.onprogress = event => {
            if (event.lengthComputable) $("progress").value = 100 * event.loaded / event.total;
        };
        upload.onload = () => upload.status === 200 ? resolve() : reject(new Error("invalid_signed_manifest"));
        upload.onerror = upload.ontimeout = () => reject(new Error("image_transfer_failed"));
        upload.send(file);
    });
    notice(status("restarting"));
}));

function localize() {
    const language = $("language").value;
    document.documentElement.lang = language;
    document.querySelectorAll("[data-en]").forEach(node => { node.textContent = node.dataset[language]; });
    localStorage.setItem("osb-language", language);
}

$("language").value = localStorage.getItem("osb-language") === "de" || !localStorage.getItem("osb-language")
    && navigator.language.startsWith("de") ? "de" : "en";
$("language").addEventListener("change", safe(async () => { localize(); await navigate(); }));
window.addEventListener("hashchange", safe(navigate));
localize();
safe(navigate)();
setInterval(() => {
    if (page === "dashboard") dashboard().catch(() => {});
    if (page === "system") otaState().catch(() => {});
}, 4500);
