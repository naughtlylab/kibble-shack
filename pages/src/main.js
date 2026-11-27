import { LitElement, html, css } from 'lit';
import { tailwindStyles } from './tailwind-styles.js';

const SERVICE_UUID = "1710ccf7-8e1b-4e1d-9070-d359796f0a35"
const CREDENTIALS_UUID = "14c7022c-54a8-4259-8097-5ac2e5cc7bf4"
const STATUS_UUID = "a1b2c3d4-e5f6-4a5b-8c9d-0e1f2a3b4c5d" // notifies CONNECTING / OK:<ip> / ERROR:<reason>

class KibbleShackProvisioning extends LitElement {
  constructor() {
    super();
  }

  static styles = [
    tailwindStyles,
    css`:host { display: block; width: 100%; max-width: 28rem; }`
  ];

  firstUpdated() {
    this.setupEventListeners();
  }

  render() {
    return html`
      <div class="bg-slate-800 rounded-2xl p-8 shadow-2xl border border-slate-700 flex flex-col gap-6 font-sans">
        
        <div>
          <h2 class="text-2xl font-bold text-white mb-1">KibbleShack Setup</h2>
          <p class="text-slate-400 text-sm">Provision your device over Bluetooth.</p>
        </div>

        <div class="flex flex-col gap-4">
          <div>
              <label class="block text-sm font-medium text-slate-300 mb-1.5">WiFi Network (SSID)</label>
              <input type="text" id="ssidInput" placeholder="MyHomeNetwork"
                     class="w-full px-4 py-2.5 bg-slate-900 border border-slate-600 rounded-lg text-white placeholder-slate-500 focus:outline-none focus:border-blue-500 focus:ring-1 focus:ring-blue-500 transition-colors">
          </div>
          
          <div>
              <label class="block text-sm font-medium text-slate-300 mb-1.5">WiFi Password</label>
              <input type="password" id="passInput" placeholder="SecretPassword"
                     class="w-full px-4 py-2.5 bg-slate-900 border border-slate-600 rounded-lg text-white placeholder-slate-500 focus:outline-none focus:border-blue-500 focus:ring-1 focus:ring-blue-500 transition-colors">
          </div>
          
          <div>
              <label class="block text-sm font-medium text-slate-300 mb-1.5">Device Hostname (mDNS)</label>
              <input type="text" id="hostInput" value="kibbleshack"
                     class="w-full px-4 py-2.5 bg-slate-900 border border-slate-600 rounded-lg text-white placeholder-slate-500 focus:outline-none focus:border-blue-500 focus:ring-1 focus:ring-blue-500 transition-colors">
          </div>
        </div>

        <button id="connectBtn" 
                class="w-full bg-blue-600 hover:bg-blue-500 active:bg-blue-700 text-white font-semibold py-3 px-4 rounded-lg shadow-lg shadow-blue-500/20 transition-all transform active:scale-[0.98]">
            Connect & Provision
        </button>
        
        <!-- Hidden by default, revealed when provisioning starts -->
        <div id="statusBox" class="hidden p-4 rounded-r-lg bg-slate-900 border-l-4 text-sm leading-relaxed tracking-wide">
        </div>
      </div>
  `;
  }

  setupEventListeners() {
    const btn = this.shadowRoot.getElementById('connectBtn');
    btn.addEventListener('click', () => this.handleProvisioning());
  }

  updateStatus(message, type = 'normal') {
    const box = this.shadowRoot.getElementById('statusBox');
    
    // Base classes applied to every state
    let classes = 'block p-4 rounded-r-lg bg-slate-900 border-l-4 text-sm leading-relaxed tracking-wide transition-all ';
    
    // Apply dynamic colors based on state
    if (type === 'error') {
        classes += 'border-red-500 text-red-400';
    } else if (type === 'success') {
        classes += 'border-green-500 text-green-400';
    } else {
        classes += 'border-blue-500 text-blue-300';
    }
    
    box.className = classes;
    box.innerHTML = message;
  }

  async handleProvisioning() {
    const ssid = this.shadowRoot.getElementById('ssidInput').value;
    const password = this.shadowRoot.getElementById('passInput').value;
    const hostname = (this.shadowRoot.getElementById('hostInput').value.trim() || 'kibbleshack').toLowerCase();

    if (!ssid) {
      this.updateStatus('Please enter a WiFi SSID.', 'error');
      return;
    }
    if (!HOSTNAME_PATTERN.test(hostname)) {
      this.updateStatus('The hostname may only contain letters, digits and hyphens (max 32), and can\'t start or end with a hyphen.', 'error');
      return;
    }
    if (password.length > 63) {
      this.updateStatus('The WiFi password can be at most 63 characters.', 'error');
      return;
    }

    const button = this.shadowRoot.getElementById('connectBtn');
    button.disabled = true;
    try {
      await this.connect();
      this.hostname = hostname;

      this.updateStatus('Sending credentials...');
      const credentials = await this.service.getCharacteristic(CREDENTIALS_UUID);
      await credentials.writeValue(new TextEncoder().encode(`${ssid};;;${password};;;${hostname}`));
      this.updateStatus('Credentials sent. Waiting for the feeder to join the network...');
    } catch (error) {
      console.error('BLE Error:', error);
      this.updateStatus(`Error: ${escapeHtml(error.message)}`, 'error');
    } finally {
      button.disabled = false;
    }
  }

  // Connects (or reuses the connection from a previous attempt) and subscribes to status updates.
  async connect() {
    if (this.device?.gatt.connected && this.service) {
      return;
    }
    this.updateStatus('Requesting Bluetooth device...');
    this.device = await navigator.bluetooth.requestDevice({ filters: [{ services: [SERVICE_UUID] }] });

    this.updateStatus('Connecting to the feeder...');
    const server = await this.device.gatt.connect();
    this.service = await server.getPrimaryService(SERVICE_UUID);

    const status = await this.service.getCharacteristic(STATUS_UUID);
    await status.startNotifications();
    status.addEventListener('characteristicvaluechanged', (event) => {
      this.handleStatus(new TextDecoder('utf-8').decode(event.target.value));
    });
  }

  // Status protocol: see src/BluetoothProvisioningService.h.
  handleStatus(message) {
    if (message === 'CONNECTING') {
      this.updateStatus('The feeder is joining your WiFi network...');
      return;
    }
    if (message.startsWith('OK:')) {
      const ip = escapeHtml(message.slice(3));
      const host = escapeHtml(this.hostname);
      this.updateStatus(`
          <strong class="text-green-300 text-base block mb-2">✅ Connected to WiFi!</strong>
          <div class="flex flex-col gap-1">
              <span>Direct IP: <a href="http://${ip}" class="text-blue-400 hover:text-blue-300 underline underline-offset-2">http://${ip}</a></span>
              <span>mDNS: <a href="http://${host}.local" class="text-blue-400 hover:text-blue-300 underline underline-offset-2">http://${host}.local</a></span>
          </div>
          <em class="block mt-3 text-slate-400">The feeder is restarting. Redirecting in 8 seconds...</em>
      `, 'success');
      setTimeout(() => {
        window.location.href = `http://${message.slice(3)}`;
      }, 8000);
      return;
    }
    const errors = {
      'ERROR:INVALID': 'The feeder rejected the settings. Check the network name and hostname.',
      'ERROR:NO_NETWORK': 'The feeder couldn\'t find that WiFi network. Check the name, and that it\'s a 2.4 GHz network.',
      'ERROR:FAILED': 'The feeder couldn\'t connect. Check the password and try again.',
    };
    this.updateStatus(errors[message] ?? `Unexpected response: ${escapeHtml(message)}`, 'error');
  }
}

const HOSTNAME_PATTERN = /^(?!-)[a-z0-9-]{1,32}(?<!-)$/;

function escapeHtml(text) {
  return String(text).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);
}

customElements.define('kibble-shack-provisioning', KibbleShackProvisioning);