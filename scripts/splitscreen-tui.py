#!/usr/bin/env python3
"""Live split-screen tuner for chiaki-ng's native split-screen shaders.

Edits <ConfigLocation>/Chiaki/splitscreen.conf and the .hook files in place;
chiaki-ng watches those files and reloads them automatically on its render
thread while a stream is running. Only the Python standard library is used.

Usage:
    scripts/splitscreen-tui.py [--config-dir PATH] [--list]
"""

import argparse
import curses
import os
import shutil
import sys
from pathlib import Path

MODES = ["off", "halfcrop", "tetris", "superview"]
MODE_LABELS = {
    "off": "Off (untouched)",
    "halfcrop": "HalfCrop (source crop)",
    "tetris": "TetrisHUD (center 16:9 + HUD)",
    "superview": "SuperView (edge squish)",
}
MODE_DESCRIPTIONS = {
    "off": "Standard untouched rendering.",
    "halfcrop": "Crops the selected split-screen half; normal/stretch/zoom handled by libplacebo.",
    "tetris": "Center 960x540 region at 1:1 aspect + minimap (top-left) and ammo (bottom-right) boxes.",
    "superview": "Non-linear quintic edge squish; center_scale 0.50 = strongest, 1.00 = uniform.",
}
HALVES = ["bottom", "top"]
HALF_LABELS = {"bottom": "bottom (Player 2)", "top": "top (Player 1)"}

DEFAULT_FILES = [
    "splitscreen.conf",
    "splitscreen_tetris.hook",
    "splitscreen_superview.hook",
]


def find_config_dir(explicit):
    if explicit:
        return Path(explicit).expanduser()
    env = os.environ.get("CHIAKI_SPLITSCREEN_CONFIG_DIR")
    if env:
        return Path(env).expanduser()
    candidates = []
    if os.environ.get("XDG_CONFIG_HOME"):
        candidates.append(Path(os.environ["XDG_CONFIG_HOME"]) / "Chiaki")
    candidates.append(Path.home() / ".config" / "Chiaki")
    candidates.append(
        Path.home() / ".var/app/io.github.streetpea.Chiaki4deck/config/Chiaki"
    )
    for candidate in candidates:
        if (candidate / "splitscreen.conf").exists() or (
            candidate / "splitscreen_tetris.hook"
        ).exists():
            return candidate
    return candidates[0]


def ensure_default_files(config_dir):
    repo_defaults = (
        Path(__file__).resolve().parent.parent / "gui" / "res" / "shaders"
    )
    config_dir.mkdir(parents=True, exist_ok=True)
    for name in DEFAULT_FILES:
        dest = config_dir / name
        if dest.exists():
            continue
        source = repo_defaults / name
        if not source.exists():
            raise FileNotFoundError(
                f"Missing {dest} and fallback {source}; run chiaki-ng once or pass --config-dir"
            )
        shutil.copyfile(source, dest)


def read_conf(path):
    values = {}
    if not path.exists():
        return values
    for line in path.read_text().splitlines():
        stripped = line.strip()
        if (
            not stripped
            or stripped.startswith("#")
            or stripped.startswith(";")
            or "=" not in stripped
        ):
            continue
        key, value = stripped.split("=", 1)
        values[key.strip().lower()] = value.strip()
    return values


def set_conf_value(path, key, value):
    lines = path.read_text().splitlines() if path.exists() else []
    out = []
    replaced = False
    for line in lines:
        stripped = line.strip()
        if (
            stripped
            and not stripped.startswith("#")
            and not stripped.startswith(";")
            and "=" in stripped
        ):
            k = stripped.split("=", 1)[0].strip().lower()
            if k == key.lower():
                if not replaced:
                    out.append(f"{key}={value}")
                    replaced = True
                continue
        out.append(line)
    if not replaced:
        out.append(f"{key}={value}")
    path.write_text("\n".join(out) + "\n")


def read_hook_params(path):
    lines = path.read_text().splitlines()
    params = {}
    i = 0
    while i < len(lines):
        line = lines[i].strip()
        if line.startswith("//!PARAM "):
            name = line[len("//!PARAM ") :].strip()
            j = i + 1
            value = None
            while j < len(lines):
                stripped = lines[j].strip()
                if stripped.startswith(
                    ("//!PARAM ", "//!HOOK", "//!TEXTURE", "//!BUFFER")
                ):
                    break
                if stripped.startswith("//!"):
                    j += 1
                    continue
                if stripped and not stripped.startswith("//"):
                    value = stripped
                    break
                j += 1
            if value is not None:
                params[name] = float(value) if _is_float(value) else int(value)
                i = j + 1
                continue
        i += 1
    return params


def _is_float(text):
    try:
        float(text)
        return True
    except ValueError:
        return False


def set_hook_param(path, name, value_text):
    lines = path.read_text().splitlines()
    out = []
    i = 0
    found = False
    marker = f"//!PARAM {name}"
    while i < len(lines):
        line = lines[i]
        out.append(line)
        if line.strip() == marker:
            found = True
            i += 1
            while i < len(lines):
                stripped = lines[i].strip()
                if (
                    stripped.startswith("//!")
                    or not stripped
                    or stripped.startswith("//")
                ):
                    out.append(lines[i])
                    i += 1
                    continue
                out.append(value_text)
                i += 1
                break
            continue
        i += 1
    if not found:
        raise KeyError(f"Parameter {name} not found in {path}")
    path.write_text("\n".join(out).rstrip() + "\n")


def format_float(value, decimals):
    return f"{value:.{decimals}f}"


# (kind, file_key, key_or_param, label, min, max, step, decimals, kind_extra)
ROWS = [
    {
        "kind": "conf_choice",
        "key": "mode",
        "label": "Split-screen preset",
        "choices": MODES,
        "labels": MODE_LABELS,
    },
    {
        "kind": "conf_choice",
        "key": "half",
        "label": "Active split-screen half",
        "choices": HALVES,
        "labels": HALF_LABELS,
    },
    {
        "kind": "conf_text",
        "key": "custom_shader",
        "label": "Custom .hook override path",
    },
    {
        "kind": "hook_float",
        "file": "superview",
        "param": "center_scale",
        "label": "SuperView center_scale",
        "min": 0.50,
        "max": 1.00,
        "step": 0.05,
        "decimals": 2,
    },
]

for group, label in [("minimap", "Minimap"), ("ammo", "Ammo/Streaks")]:
    for suffix, axis in [
        ("x0", "left"),
        ("y0", "top"),
        ("x1", "right"),
        ("y1", "bottom"),
    ]:
        ROWS.append(
            {
                "kind": "hook_float",
                "file": "tetris",
                "param": f"{group}_src_{suffix}",
                "label": f"{label} source {axis} (in half)",
                "min": 0.0,
                "max": 1.0,
                "step": 0.01,
                "decimals": 3,
            }
        )
for group, label in [("minimap", "Minimap"), ("ammo", "Ammo/Streaks")]:
    for suffix, axis in [
        ("x0", "left"),
        ("y0", "top"),
        ("x1", "right"),
        ("y1", "bottom"),
    ]:
        ROWS.append(
            {
                "kind": "hook_float",
                "file": "tetris",
                "param": f"{group}_dst_{suffix}",
                "label": f"{label} output {axis} (16:9)",
                "min": 0.0,
                "max": 1.0,
                "step": 0.01,
                "decimals": 3,
            }
        )


class Model:
    def __init__(self, config_dir):
        self.config_dir = config_dir
        ensure_default_files(config_dir)
        self.conf_path = config_dir / "splitscreen.conf"
        self.hook_paths = {
            "tetris": config_dir / "splitscreen_tetris.hook",
            "superview": config_dir / "splitscreen_superview.hook",
        }
        self.reload()

    def reload(self):
        self.conf = read_conf(self.conf_path)
        self.hooks = {
            "tetris": read_hook_params(self.hook_paths["tetris"]),
            "superview": read_hook_params(self.hook_paths["superview"]),
        }

    def get_row_value(self, row):
        if row["kind"] in ("conf_choice", "conf_text"):
            default = "bottom" if row["key"] == "half" else ("off" if row["key"] == "mode" else "")
            return self.conf.get(row["key"], default)
        return self.hooks[row["file"]].get(row["param"])

    def format_row_value(self, row):
        value = self.get_row_value(row)
        if row["kind"] == "conf_choice":
            return row["labels"].get(value, value)
        if row["kind"] == "conf_text":
            return value if value else "(empty - default hook files)"
        if value is None:
            return "(missing)"
        return format_float(value, row["decimals"])

    def change_row(self, row, delta):
        if row["kind"] == "conf_choice":
            choices = row["choices"]
            current = self.get_row_value(row)
            index = choices.index(current) if current in choices else 0
            new_value = choices[(index + delta) % len(choices)]
            set_conf_value(self.conf_path, row["key"], new_value)
            self.conf[row["key"]] = new_value
            if row["key"] == "half":
                half_value = "1" if new_value == "top" else "0"
                for hook_key in ("tetris", "superview"):
                    try:
                        set_hook_param(
                            self.hook_paths[hook_key], "use_top_half", half_value
                        )
                        self.hooks[hook_key]["use_top_half"] = int(half_value)
                    except KeyError:
                        pass
            return f"Saved {row['key']}={new_value} (chiaki-ng reloads live)"
        if row["kind"] == "hook_float":
            current = self.get_row_value(row)
            if current is None:
                return f"Parameter {row['param']} missing"
            new_value = current + delta * row["step"]
            new_value = max(row["min"], min(row["max"], round(new_value, 6)))
            text = format_float(new_value, row["decimals"])
            set_hook_param(self.hook_paths[row["file"]], row["param"], text)
            self.hooks[row["file"]][row["param"]] = float(text)
            return f"Saved {row['param']}={text} (chiaki-ng reloads live)"
        return ""

    def set_conf_text(self, row, text):
        set_conf_value(self.conf_path, row["key"], text.strip())
        self.conf[row["key"]] = text.strip()
        return f"Saved {row['key']}={text.strip() or '(empty)'}"


def run_tui(stdscr, model):
    curses.curs_set(0)
    stdscr.keypad(True)
    selected = 0
    status = "Changes are written immediately; chiaki-ng hot-reloads them."
    offset = 0

    while True:
        stdscr.erase()
        height, width = stdscr.getmaxyx()
        lines = []
        lines.append(("header", "chiaki-ng Split-Screen Tuner"))
        lines.append(("dim", f"Config dir: {model.config_dir}"))
        mode = model.conf.get("mode", "off")
        lines.append(("dim", f"Preset: {MODE_DESCRIPTIONS.get(mode, mode)}"))
        lines.append(("blank", ""))
        body_start = len(lines)
        visible_rows = max(1, height - body_start - 4)
        if selected < offset:
            offset = selected
        elif selected >= offset + visible_rows:
            offset = selected - visible_rows + 1

        for idx in range(offset, min(len(ROWS), offset + visible_rows)):
            row = ROWS[idx]
            marker = ">" if idx == selected else " "
            value = model.format_row_value(row)
            label = row["label"]
            text = f" {marker} {label:<38} {value}"
            attr = curses.A_REVERSE if idx == selected else curses.A_NORMAL
            try:
                stdscr.addnstr(len(lines), 0, text, width - 1, attr)
            except curses.error:
                pass
            lines.append(("row", text))

        # Header overwrites what we drew above; simpler: draw header after? We used addnstr at line indices.
        # Redraw header lines 0..2 on top (they were at indices 0..2 before rows).
        for i in range(body_start):
            kind, text = lines[i]
            attr = curses.A_BOLD if kind == "header" else curses.A_DIM
            try:
                stdscr.addnstr(i, 0, text, width - 1, attr)
            except curses.error:
                pass

        footer_y = height - 3
        try:
            stdscr.addnstr(footer_y, 0, status, width - 1, curses.A_BOLD)
            stdscr.addnstr(
                footer_y + 1,
                0,
                "Up/Down select  Left/Right or +/- change  1-4 set preset  Enter edit text  r reload  q quit",
                width - 1,
                curses.A_DIM,
            )
            stdscr.addnstr(
                footer_y + 2,
                0,
                "Also available: Ctrl+B cycles presets and Ctrl+R reloads files inside chiaki-ng.",
                width - 1,
                curses.A_DIM,
            )
        except curses.error:
            pass

        stdscr.refresh()
        try:
            key = stdscr.getch()
        except KeyboardInterrupt:
            break

        if key in (ord("q"), ord("Q")):
            break
        if key in (curses.KEY_UP, ord("k")):
            selected = (selected - 1) % len(ROWS)
            continue
        if key in (curses.KEY_DOWN, ord("j")):
            selected = (selected + 1) % len(ROWS)
            continue
        if key in (ord("r"), ord("R")):
            try:
                model.reload()
                status = "Reloaded config and .hook files from disk."
            except Exception as exc:  # noqa: BLE001
                status = f"Reload failed: {exc}"
            continue

        row = ROWS[selected]
        if key in (ord("1"), ord("2"), ord("3"), ord("4")):
            target = MODES[int(chr(key)) - 1]
            try:
                set_conf_value(model.conf_path, "mode", target)
                model.conf["mode"] = target
                status = f"Saved mode={target} (chiaki-ng reloads live)"
            except Exception as exc:  # noqa: BLE001
                status = f"Write failed: {exc}"
            continue

        if row["kind"] == "conf_text":
            if key in (curses.KEY_ENTER, ord("\n"), ord("\r")):
                prompt = f"{row['label']} (empty clears): "
                try:
                    curses.echo()
                    stdscr.addnstr(height - 4, 0, prompt, width - 1)
                    stdscr.refresh()
                    raw = stdscr.getstr(height - 4, min(len(prompt), max(0, width - 2)), 512)
                    text = raw.decode("utf-8", "replace")
                finally:
                    curses.noecho()
                if text is None:
                    pass
                else:
                    status = model.set_conf_text(row, text)
            continue

        delta = 0
        if key in (curses.KEY_LEFT, ord("h"), ord("-")):
            delta = -1
        elif key in (curses.KEY_RIGHT, ord("l"), ord("+"), ord("=")):
            delta = 1
        elif key in (curses.KEY_ENTER, ord("\n"), ord("\r")):
            delta = 1
        if delta:
            try:
                status = model.change_row(row, delta) or status
            except Exception as exc:  # noqa: BLE001
                status = f"Write failed: {exc}"


def print_listing(model):
    print(f"Config dir: {model.config_dir}")
    for row in ROWS:
        print(f"  {row['label']:<38} {model.format_row_value(row)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config-dir", help="Override <ConfigLocation>/Chiaki directory")
    parser.add_argument("--list", action="store_true", help="Print current values and exit")
    args = parser.parse_args()

    config_dir = find_config_dir(args.config_dir)
    try:
        model = Model(config_dir)
    except Exception as exc:  # noqa: BLE001
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    if args.list or not sys.stdout.isatty():
        print_listing(model)
        if not args.list and not sys.stdout.isatty():
            print("\nRun this script in a terminal for the interactive TUI.", file=sys.stderr)
        return 0

    try:
        curses.wrapper(run_tui, model)
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
