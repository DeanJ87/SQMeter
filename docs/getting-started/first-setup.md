---
description: "First boot of an SQMeter: join its setup hotspot, connect it to your WiFi and open the dashboard."
---

# First Boot

SQMeter ships with no WiFi credentials. On first power-on it starts in **hotspot mode** — it broadcasts its own open WiFi network so you can configure it from any phone or laptop.

<!-- diagram: DIA-07
sources: src/WiFiManager.cpp#WiFiManager::begin src/WiFiManager.cpp#WiFiManager::startCaptivePortal src/WiFiManager.cpp#WiFiManager::updateCredentials lib/CaptiveDns/ src/WebServerApi.cpp#WebServer::pollWiFiConnect src/WebServer.cpp#WebServer::setupStaticRoutes src/main.cpp#loop
blocking: false
fingerprint: 01f937b5a79b5f21
-->
<figure class="diagram" markdown>

```mermaid
sequenceDiagram
    accTitle: First setup
    accDescr: The device opens the SQM-Setup hotspot and answers every name lookup with itself, so the phone's sign-in window opens the WiFi setup screen. After you pick a network, the device joins it while keeping the hotspot, saves it once joined, shows its new address and restarts on your network about 15 seconds later.
    participant P as Phone or laptop
    participant D as SQMeter
    participant R as Your WiFi
    Note over D: No saved network, or it isn't joined within 45 s of power-on
    D->>D: Open the SQM-Setup hotspot, 192.168.4.1
    P->>D: Join SQM-Setup
    P->>D: Look up any name
    D-->>P: Every name is 192.168.4.1
    P->>D: Sign-in check, e.g. /hotspot-detect.html
    D-->>P: Redirect to /wifi
    Note over P: The sign-in window shows the WiFi setup screen
    P->>D: Choose a network, enter its password
    D->>R: Join, keeping the hotspot up
    opt Joined within 10 s
        D->>D: Save the network
        D-->>P: Joined: sqmeter.local and its IP
        D->>D: About 15 s later, restart on your network
        P->>R: Rejoin your own network
        P->>D: Open sqmeter.local or the IP
    end
    opt Wrong password or no answer within 10 s
        D-->>P: Not joined, try again
    end
```

<figcaption>First setup: from the SQM-Setup hotspot to the device on your own network.</figcaption>
</figure>

??? info "Diagram in words"

    1. With no saved network, or when the saved one hasn't been joined within 45 seconds of power-on, the device opens the open **SQM-Setup** hotspot at 192.168.4.1 (and keeps retrying the saved network in the background).
    2. Your phone or laptop joins SQM-Setup. The device answers every name lookup with its own address, and redirects the system's sign-in checks (such as `/hotspot-detect.html`) to `/wifi`, so the sign-in window opens the WiFi setup screen. Only requests that arrive over the hotspot are redirected: from your home network the device never sends a browser to 192.168.4.1.
    3. You choose a network and enter its password. The device joins it while keeping the hotspot up.
    4. **Joined within 10 seconds**: the device saves the network, the screen shows `sqmeter.local` and the IP, and about 15 seconds later the device restarts on your network and the hotspot goes. Rejoin your own network and open that address.
    5. **Wrong password or no answer**: the screen says it didn't join, and you can try again.

---

## Step 1 — Power On

Connect the ESP32 to USB or a 5V supply (on the ETH-THT board: PoE, or 12 V into J1; never a computer on the module's USB-C while PoE is live). On the ETH-THT board you can skip WiFi: plug in a network cable and open `http://sqmeter.local` (see [Wired Ethernet](#wired-ethernet-eth-tht-board) below). Without a cable, within a few seconds it broadcasts:

```
SSID:     SQM-Setup
Password: (none — open network)
```

---

## Step 2 — Connect to the Hotspot

Connect your phone or laptop to **SQM-Setup**. No password required.

=== "iOS / Android"
    A **"Sign in to network"** notification will appear automatically. Tap it to open the captive portal in your browser.

=== "macOS"
    A sign-in sheet pops up automatically in Safari after joining the network.

=== "Windows"
    Click the network notification or open a browser — Windows will redirect you to the portal.

=== "Linux"
    Open a browser and navigate to `http://192.168.4.1/wifi` manually.

If no sign-in window appears on any system, open `http://192.168.4.1/wifi`.

---

## Step 3 — Configure WiFi

The sign-in window opens the **WiFi setup** screen with a list of nearby networks:

![WiFi setup screen with a list of nearby networks](../assets/screenshots/wifi-setup.png)

1. Select your home/lab network (or **Other network...** for a hidden one)
2. Enter the password
3. Tap **Connect**

When the device has joined, the screen shows its new address — `http://sqmeter.local` and its IP. About 15 seconds later the device restarts on your network and the hotspot disappears. Reconnect your phone or laptop to your own network and open that address.

If the password is wrong the screen says so and you can try again.

!!! note "2.4 GHz only"
    ESP32 does not support 5 GHz. If your router broadcasts both bands under the same SSID, the device will pick the 2.4 GHz band automatically.

---

## Step 4 — Find the Device

After connecting, SQMeter is reachable at:

```
http://sqmeter.local      # mDNS — works on most networks
http://<device-ip>        # Direct IP — always works
```

The name comes from **Settings → Network → WiFi → Hostname** (default `sqmeter`). **Advertise on the network (mDNS)** can be turned off there if your network doesn't allow multicast; then use the IP.

The IP address is logged over serial (115200 baud) if you have a monitor connected. You can also check your router's DHCP client list for a host named `sqmeter`.

---

## Step 5 — Access the Dashboard

Open the web UI. You should see live sensor readings on the Dashboard within a few seconds of the sensors initialising.

---

## If the WiFi is Down at Startup

If the saved network can't be joined within 45 seconds of power-on (for example the router is slower to start after a power cut), SQMeter also opens the **SQM-Setup** hotspot so you can change the network, and keeps retrying the saved one in the background. As soon as it reconnects, it restarts onto your network. A shorter outage at boot, or any outage later on, only reconnects: the hotspot stays closed.

If nobody joins the hotspot within 3 minutes it closes again, so the device can retry your network on its own, and it reopens 2 minutes later if the network still isn't back. Whenever the network is missing, SQMeter retries it at least once a minute and restarts its WiFi every 3 minutes (every 15 minutes while the network is out of range). If the network is in range but still not joined after 15 minutes (and nobody is on the hotspot), the device restarts itself; away from your network, out of range, it never restarts for WiFi. So when your access point restarts or drops out for a while, SQMeter rejoins by itself once it's back.

---

## WiFi Config is Persistent

Credentials live in the NVS partition — completely separate from firmware and filesystem storage:

| Action | WiFi config |
|--------|------------|
| Flash new firmware | ✅ Preserved |
| Update web UI filesystem | ✅ Preserved |
| Power cycle | ✅ Preserved |
| Full chip erase | ❌ Cleared |

To force the hotspot again (reset WiFi config):

```bash
esptool.py --chip esp32 --port PORT erase_flash
```

(`--chip esp32s3` on the ETH-THT board's ESP32-S3-ETH.)

Then re-flash from the release binaries.

## Wired Ethernet (ETH-THT board)

The ESP32-S3-ETH firmware uses the board's Ethernet port. There is nothing to set:

- **With a cable** to a live port, the device takes an address by DHCP under its hostname (`http://sqmeter.local` with mDNS on), and that becomes its main address: alerts, MQTT, time sync, Alpaca discovery and updates use it. A PoE port powers the board through the same cable.
- **WiFi is the fallback.** A saved network is still joined; while the cable has an address the device doesn't restart or reset WiFi to rejoin it, and the setup hotspot closes when nobody is using it. If the cable goes, WiFi recovery carries on as before.
- **No saved network and a cable:** the setup hotspot opens at start-up and closes once the cable has an address, so set the device up over the cable.
- **System** shows an Ethernet card (status, address, link speed, MAC), and the dashboard's Device & Network card shows the link and uses the cable's address.

!!! warning "PoE and USB-C"
    The module's USB-C 5 V and the PoE 5 V are joined on the board with nothing between them. Don't plug a computer into USB-C while PoE is live: use a data-only (power-blocking) USB adapter, or a non-PoE port for the cable while on USB.
