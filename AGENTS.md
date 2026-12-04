# Repository collaboration

Read [CONTRIBUTING.md](CONTRIBUTING.md) before changing this repository.
Then read [the agent workflow guide](docs/AGENT_WORKFLOW.md) for the established
build, install, launch and debugging procedures. If present, also read the local
`build-frame/AGENT_LOCAL_STATE.md` handoff before rediscovering machine paths or
resuming an investigation. Keep these notes current when a workflow is verified.

- Work on a topic branch and submit a pull request against `main`. Outside
  contributors must use a fork; maintainers may use repository branches.
- Do not commit or push directly to `main`, force push it, delete it, or disable
  its pull request protections to deliver a change.
- Keep changes focused and run checks appropriate to the affected behavior.
  Report what was actually verified, including any missing headset testing.
- Preserve upstream credits, licensing, player saves and unmodded desktop play.
- Do not add game assets, extracted caches, memory dumps, saves, downloaded
  dependencies, build output or secrets to commits or release attachments.
- Game testing uses offline local characters only.
- Every layer sent to SteamVR keeps one size at one place, through
  `steamvr/layer_slots.h` (the steady places). SteamVR remakes its copy of a
  layer place whenever the picture there changes size, and on SteamVR 2.19 each
  remake flashes the whole view on the Steam Frame (#646, #650). Put a new panel
  in the static or shared atlas, or give it a fixed place in `layer_slots.h`;
  never submit a quad whose size changes at a place, or add one from another
  swapchain. In a headset test, `Frame layers: ten seconds: N copies made or
  remade by SteamVR` stays 0 in play. See CONTRIBUTING.md, "Panels in the headset".
- When Setup installs or changes anything the plugin DLL alone does not carry
  (the loader, layouts, shaders, prepared art, a Windows setting, a pinned tool),
  bump the setup generation in `steamvr/setup_generation.h` and `.py` with a line
  saying what it needs. Developers who sync main run `Sync-Dev.cmd` to catch up.
