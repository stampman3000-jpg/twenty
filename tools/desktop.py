"""Generate mouse layouts from the frozen parameter registry after native build."""
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(os.environ["MPC_SDK"]) / "tools"))
from gui_builder import Layout

PAGES = {
    "SYNTH": range(21),
    "MOD / ESP": [*range(21, 36), 67, 68],
    "VOICE": range(36, 49),
    "VOC / FX": range(49, 67),
    "PATCH": range(69, 84),
    "COLOUR": range(84, 99),
}


def draw(project, panel=False):
    layout = Layout(str(project / "build/params.json"), accent="ffe0ac4a",
                    kit={"theme": "mpc-red", "accent": "ffe0ac4a"})
    title = "Twenty FX" if project.name == "at20_fx" else "Twenty"
    root = layout.text(title.upper(), 40, 18, 350, 64, layout.TITLE, layout.accent, "Bold")
    pages = {"MAIN": [0, 9, 10, 13, 14, 17, 18, 22, 27, 28, 29, 30, 62, 66]} if panel else PAGES
    if not panel:
        root += layout.tabs("page", list(pages), 396, 24, w=240)
    for i, (label, params) in enumerate(pages.items()):
        cells = []
        for pos, param in enumerate(params):
            cells += layout.knob_cell(param, pos % 7 * 262, pos // 7 * 244, w=250)
        root += layout.group(cells, 40, 128, 1834, 488 if panel else 732,
                             when=None if panel else layout.on_tab("page", i), name=label)
    path = project / "skins" / ("GUI-ProgramEdit.json" if panel else "GUI-Popout.json")
    layout.save(str(path), title, root, 1914, 718 if panel else 888)


for plugin in ("at20_mpc", "at20_fx"):
    folder = Path(__file__).resolve().parents[1] / "plugins" / plugin
    draw(folder)
    if plugin == "at20_mpc":
        draw(folder, True)
