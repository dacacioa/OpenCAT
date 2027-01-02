const status = document.querySelector("#firmware-status");
const installer = document.querySelector("#installer");
const channelSelector = document.querySelector("#firmware-channel");
const button = document.querySelector("#install-button");
const manifests = new Map();

const manifestPath = (channel) =>
  new URL(`../manifests/${channel}-bridge.json`, import.meta.url).href;

async function loadManifest(channel) {
  const path = manifestPath(channel);
  if (manifests.has(path)) return manifests.get(path);
  const response = await fetch(path, { cache: "no-store" });
  if (!response.ok) return null;
  const manifest = await response.json();
  if (!Array.isArray(manifest.builds) || manifest.builds.length === 0) return null;
  manifests.set(path, manifest);
  return manifest;
}

async function updateSelection() {
  const selectedChannel = channelSelector.value;
  const candidates = selectedChannel
    ? [selectedChannel]
    : ["development", "stable"];

  for (const channel of candidates) {
    const manifest = await loadManifest(channel).catch(() => null);
    if (!manifest) continue;
    button.setAttribute("manifest", manifestPath(channel));
    status.textContent = `OpenCAT bridge firmware ${manifest.version} is available in the ${channel} channel. Hardware validation status is listed below.`;
    installer.hidden = false;
    return;
  }

  button.setAttribute("manifest", "");
  installer.hidden = true;
  status.textContent = "No OpenCAT bridge firmware is currently available for the selected channel.";
}

channelSelector.addEventListener("change", updateSelection);

// Development is the only published channel. Stable remains selectable only after a stable manifest exists.
for (const channel of ["development", "stable"]) {
  const option = document.createElement("option");
  option.value = channel;
  option.textContent = channel === "development" ? "Development" : "Stable";
  channelSelector.append(option);
}
channelSelector.value = "development";
await updateSelection();
