/*
 * PS5 websrv / Homebrew Launcher extension for CTR Nitro-Fueled 120Hz / 120FPS Patch
 *
 * Install path on PS5:
 *   /data/homebrew/CTRNF-120Hz/
 *     ├── eboot.elf        (compiled ctrnf120.elf)
 *     ├── homebrew.js      (this file)
 *     └── sce_sys/
 *         └── icon0.png
 *
 * Behavior:
 *   - First launch starts the background daemon (port 6120) with 120Hz + 120FPS enabled.
 *   - Re-launching this app toggles the patch ON/OFF live and shows a PS5 notification.
 *   - Opening the Control Panel opens http://<PS5-IP>:6120 directly in the browser.
 */

async function main() {
    const PAYLOAD = window.workingDir + "/eboot.elf";
    const DAEMON_PORT = 6120;
    const DAEMON_URL = "http://" + window.location.hostname + ":" + DAEMON_PORT;

    return {
        mainText: "CTR NF 120Hz / 120FPS",
        secondaryText: "Toggle 120Hz & 120FPS Patch (PS5 14.xx)",
        onclick: async () => {
            return {
                path: PAYLOAD,
                args: ["--toggle"],
                env: {}
            };
        },
        options: [
            {
                text: "Toggle ON / OFF",
                onclick: async () => ({
                    path: PAYLOAD,
                    args: ["--toggle"],
                    env: {}
                })
            },
            {
                text: "Enable 120Hz + 120FPS",
                onclick: async () => ({
                    path: PAYLOAD,
                    args: ["--enable"],
                    env: {}
                })
            },
            {
                text: "Disable Patch (Restore Stock)",
                onclick: async () => ({
                    path: PAYLOAD,
                    args: ["--disable"],
                    env: {}
                })
            },
            {
                text: "Open Full Control Panel (:6120)",
                onclick: async () => {
                    window.location.href = DAEMON_URL;
                    return null;
                }
            },
            {
                text: "Stop & Unload Daemon",
                onclick: async () => ({
                    path: PAYLOAD,
                    args: ["--stop"],
                    env: {}
                })
            }
        ]
    };
}
