const channels = ["development", "stable"];
const status = document.querySelector("#firmware-status");
const installer = document.querySelector("#installer");
const selector = document.querySelector("#firmware-channel");
const button = document.querySelector("#install-button");
const manifests = new Map();

async function loadChannel(channel) {
  const response = await fetch(`manifests/${channel}.json`, { cache: "no-store" });
  if (!response.ok) return null;
  const manifest = await response.json();
  if (!Array.isArray(manifest.builds) || manifest.builds.length === 0) return null;
  return manifest;
}

for (const channel of channels) {
  const manifest = await loadChannel(channel).catch(() => null);
  if (!manifest) continue;
  manifests.set(channel, manifest);
  const option = document.createElement("option");
  option.value = channel;
  option.textContent = channel === "stable" ? `Stable (${manifest.version})` : `Development (${manifest.version})`;
  selector.append(option);
}

if (manifests.size === 0) {
  status.textContent = "No firmware is currently available to install.";
} else {
  const selected = manifests.has("stable") ? "stable" : manifests.keys().next().value;
  selector.value = selected;
  button.setAttribute("manifest", `manifests/${selected}.json`);
  installer.hidden = false;
  status.textContent = "Development firmware is available. It has not been tested on physical hardware and must not be used with a radio until the electrical checks are complete.";
  selector.addEventListener("change", () => {
    button.setAttribute("manifest", `manifests/${selector.value}.json`);
  });
}
