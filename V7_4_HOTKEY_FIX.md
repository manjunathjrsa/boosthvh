# V7.4: V/P hotkey repair

The v7.3 log confirms the module loaded, but its "installed" line was printed
after queuing text and did not verify a binding or camera action. Its camera
aliases also tracked their own toggle state rather than the native camera.

V7.4 registers `cw_thirdperson_toggle` and `cw_cmdrate_one` as native commands,
refreshes their V/P bindings from the game thread with unrestricted ClientCmd,
and handles both keys directly through the existing window hook and frame
polling. Shared held-key state prevents repeated or duplicate actions across
these paths. Chat, console, menus, profile/key editing and loss of foreground
focus block key actions. P can also work while the local player is dead.

V reads the CInput camera state and invokes the same native camera callback
used by `thirdperson` or `firstperson`. The local build's input pointer, vtable,
camera getter and callback bytes were checked by static inspection. It verifies
the state immediately and again after two frames. P queues exactly
`cl_cmdrate 1` through unrestricted ClientCmd and checks the stored ConVar value
after execution. A requested value is distinct from what the engine accepts;
the installed client's rate constructor specifies bounds of 10–100, and server
policy can additionally affect the effective send rate. No engine bounds are
silently bypassed.

Diagnostics:

- `UTILITY INPUT`: game-thread handling ready and binding update queued.
- `HOTKEY V` / `HOTKEY V RESULT`: camera state before/after and deferred check.
- `HOTKEY P` / `HOTKEY P RESULT`: requested command and stored client value.

Verified native sites: unrestricted command queue at engine `0x20023F00`;
input pointer at client `0x2439D408`, vtable `0x2433CCEC`, camera getter
`0x240F4DA0`, third-/first-person callbacks `0x240F4A20` / `0x240F4A30`;
`cl_cmdrate` singleton `0x20374CB0`, name `0x202E69D0`. These are used only
inside the application's existing engine/client build gate, with additional
signature, pointer and name checks.

Validation: Release Win32 compilation/linking and static source/binary review.
No gameplay or key injection was performed. Output:
`Release/Compitator_Ware_v7_4.cpl`; hashes/build details:
`Release/V7_4_BUILD_MANIFEST.json`. Restart the previously injected game before
loading this version; a replaced disk file does not replace the pinned module.
