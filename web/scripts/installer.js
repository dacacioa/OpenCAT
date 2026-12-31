const status = document.querySelector("#firmware-status");
const installer = document.querySelector("#installer");
const typeSelector = document.querySelector("#firmware-type");
const channelSelector = document.querySelector("#firmware-channel");
const button = document.querySelector("#install-button");
const manifests = new Map();

const manifestPath = (type, channel) =>
  `manifests/${channel}${type === "bridge" ? "-bridge" : ""}.json`;

async function loadManifest(type, channel) {
  const path = manifestPath(type, channel);
  if (manifests.has(path)) return manifests.get(path);
  const response = await fetch(path, { cache: "no-store" });
  if (!response.ok) return null;
  const manifest = await response.json();
  if (!Array.isArray(manifest.builds) || manifest.builds.length === 0) return null;
  manifests.set(path, manifest);
  return manifest;
}

async function updateSelection() {
  const type = typeSelector.value;
  const selectedChannel = channelSelector.value;
  const candidates = selectedChannel
    ? [selectedChannel]
    : ["development", "stable"];

  for (const channel of candidates) {
    const manifest = await loadManifest(type, channel).catch(() => null);
    if (!manifest) continue;
    button.setAttribute("manifest", manifestPath(type, channel));
    status.textContent = type === "bridge"
      ? `Development bridge firmware ${manifest.version} is available. It has not been tested with a radio or physical hardware.`
      : `Development diagnostic firmware ${manifest.version} is available. It has not been tested on physical hardware.`;
    installer.hidden = false;
    return;
  }

  button.setAttribute("manifest", "");
  installer.hidden = true;
  status.textContent = `No ${type === "bridge" ? "bridge" : "diagnostic"} firmware is currently available for the selected channel.`;
}

typeSelector.addEventListener("change", updateSelection);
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
