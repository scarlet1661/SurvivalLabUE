"""Run only via the isolated editor Esc check. No project preference changes."""
import time
import unreal

args = unreal.SystemLibrary.get_command_line().split()
required = ("-RidgeCabin", "-RidgeFog", "-RidgeEscapeView", "-RenderOffscreen", "-unattended")
if not all(a in args for a in required) or not any(a.startswith("-RidgeSlot=Cabin_") for a in args):
    raise RuntimeError("Requires a separate offscreen editor and a test slot")

editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
started = time.monotonic()
seen_world = False

def observe(dt):
    global seen_world
    if editor.is_in_play_in_editor():
        seen_world = True
    elif seen_world or time.monotonic() - started > 90:
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log_warning("RIDGE_ESC session ended or did not start. Check RIDGE_END for completion.")
        unreal.SystemLibrary.quit_editor()

handle = unreal.register_slate_post_tick_callback(observe)
unreal.log("RIDGE_ESC requesting play in the level viewport")
editor.editor_request_begin_play()
