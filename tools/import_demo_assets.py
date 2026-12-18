"""Verify Demo data.json against base.inc/base.cpp and import compressed assets for V2.0."""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
DEMO_RES = Path(r"E:\Codex-Naturalis\codex-naturalis-main-demo\src\main\resources")
ASSETS_DIR = ROOT / "assets"

SYMBOL_MAP = {
    "Plant": "0",
    "Animal": "1",
    "Fungi": "2",
    "Insect": "3",
    "Feather": "4",
    "Potion": "5",
    "Scroll": "6",
    "EmptyCorner": "7",
    "NoCorner": "8",
    "null": "8",
}

EXPECTED_OBJECTIVES = [
    (87, "Fungi", "diagonalPlacingRed", "bottomLeftToTopRight"),
    (88, "Plant", "diagonalPlacingGreen", "topLeftToBottomRight"),
    (89, "Animal", "diagonalPlacingBlue", "bottomLeftToTopRight"),
    (90, "Insect", "diagonalPlacingPurple", "topLeftToBottomRight"),
    (91, "Fungi", "LShapedPlacingRed", None),
    (92, "Plant", "LShapedPlacingGreen", None),
    (93, "Animal", "LShapedPlacingBlue", None),
    (94, "Insect", "LShapedPlacingPurple", None),
    (95, "Fungi", None, None),
    (96, "Plant", None, None),
    (97, "Animal", None, None),
    (98, "Insect", None, None),
    (99, None, None, None),
    (100, None, None, None),
    (101, None, None, None),
    (102, None, None, None),
]


def parse_base_inc() -> dict[int, tuple[int, str, str, str]]:
    text = (ROOT / "src" / "core" / "base.inc").read_text(encoding="utf8")
    rows: dict[int, tuple[int, str, str, str]] = {}
    for m in re.finditer(r'\{(\d+),(\d+),"(\d{4})","(\d{4})","(\d*)","(\d{4})",(\d+),(\d+)\}', text):
        cid = int(m.group(1))
        rows[cid] = (int(m.group(2)), m.group(3), m.group(4), m.group(5))
    assert len(rows) == 86, f"Expected 86 rows in base.inc, got {len(rows)}"
    return rows


def corners_str(side: dict) -> str:
    keys = ["UpperLeftCorner", "UpperRightCorner", "BottomRightCorner", "BottomLeftCorner"]
    return "".join(SYMBOL_MAP[side[k]] for k in keys)


def verify_mappings() -> None:
    data = json.loads((DEMO_RES / "data.json").read_text(encoding="utf8"))
    rows = parse_base_inc()

    for card in data["ResourceCards"]["list"] + data["GoldCards"]["list"]:
        cid = card["Id"]
        kingdom, front_p, back_p, _ = rows[cid]
        assert str(kingdom) == SYMBOL_MAP[card["Kingdom"]], f"Card {cid} kingdom mismatch"
        assert front_p == corners_str(card["FrontSide"]), f"Card {cid} front corners mismatch"
        assert back_p == "7777", f"Card {cid} back corners mismatch"
        assert (DEMO_RES / "cards" / card["FrontImage"]).is_file(), f"Missing {card['FrontImage']}"
        assert (DEMO_RES / "cards" / card["BackImage"]).is_file(), f"Missing {card['BackImage']}"

    for card in data["StarterCards"]["list"]:
        cid = card["Id"]
        _, front_p, back_p, center_s = rows[cid]
        assert front_p == corners_str(card["FrontSide"]), f"Starter {cid} front corners mismatch"
        assert back_p == corners_str(card["BackSide"]), f"Starter {cid} back corners mismatch"
        demo_perm = "".join(SYMBOL_MAP[s] for s in card["FrontSide"]["PermanentResource"])
        assert sorted(center_s) == sorted(demo_perm), f"Starter {cid} permanent mismatch: {center_s} vs {demo_perm}"
        assert (DEMO_RES / "cards" / card["FrontImage"]).is_file(), f"Missing {card['FrontImage']}"
        assert (DEMO_RES / "cards" / card["BackImage"]).is_file(), f"Missing {card['BackImage']}"

    objs = data["ObjectiveCards"]["list"]
    assert len(objs) == 16, f"Expected 16 objectives, got {len(objs)}"
    for idx, obj in enumerate(objs):
        exp_id, exp_k, exp_cond, exp_dir = EXPECTED_OBJECTIVES[idx]
        assert obj["Id"] == exp_id, f"Objective[{idx}] id mismatch: {obj['Id']} vs {exp_id}"
        if exp_k is not None:
            k = obj.get("PrimaryKingdom") or obj.get("Resource")
            assert k == exp_k, f"Objective {exp_id} kingdom mismatch: {k} vs {exp_k}"
        if exp_cond is not None:
            assert obj.get("Condition") == exp_cond, f"Objective {exp_id} cond mismatch: {obj.get('Condition')}"
        if exp_dir is not None:
            assert obj.get("Direction") == exp_dir, f"Objective {exp_id} dir mismatch: {obj.get('Direction')}"
        assert (DEMO_RES / "cards" / obj["FrontImage"]).is_file(), f"Missing {obj['FrontImage']}"

    print("VERIFIED: all 86 playable/starter cards + 16 objectives match base.inc/base.cpp 1:1.")


def has_transparency(im: Image.Image) -> bool:
    if im.mode in ("RGBA", "LA") or (im.mode == "P" and "transparency" in im.info):
        alpha = im.convert("RGBA").getchannel("A")
        return alpha.getextrema()[0] < 250
    return False


def save_jpg(src: Path, dst: Path, size: tuple[int, int] | None, quality: int, bg=(28, 24, 20)) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(src) as im:
        if im.mode in ("RGBA", "LA") or "transparency" in im.info:
            rgba = im.convert("RGBA")
            canvas = Image.new("RGB", rgba.size, bg)
            canvas.paste(rgba, mask=rgba.getchannel("A"))
            rgb = canvas
        else:
            rgb = im.convert("RGB")
        if size is not None:
            rgb = rgb.resize(size, Image.Resampling.LANCZOS)
        rgb.save(dst, "JPEG", quality=quality, optimize=True, progressive=True)


def save_png(src: Path, dst: Path, max_dim: int | None = None) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(src) as im:
        out = im.convert("RGBA")
        if max_dim is not None and max(out.size) > max_dim:
            out.thumbnail((max_dim, max_dim), Image.Resampling.LANCZOS)
        out.save(dst, "PNG", optimize=True)


def import_assets() -> None:
    if ASSETS_DIR.exists():
        for p in sorted(ASSETS_DIR.rglob("*"), reverse=True):
            if p.is_file():
                p.unlink()

    # 1. 117 cards -> 600x400 RGB JPEG (quality=88), clipped to rounded corners in Qt.
    cards_src = DEMO_RES / "cards"
    for p in sorted(cards_src.glob("*.png")):
        save_jpg(p, ASSETS_DIR / "cards" / (p.stem + ".jpg"), (600, 400), quality=88)

    # 2. Large backgrounds & boards.
    save_jpg(DEMO_RES / "background.jpg", ASSETS_DIR / "ui" / "background.jpg", (1920, 1280), quality=84)
    common_bg = DEMO_RES / "common_table_background.png"
    with Image.open(common_bg) as im:
        if has_transparency(im):
            save_png(common_bg, ASSETS_DIR / "ui" / "common_table_background.png", max_dim=1200)
        else:
            save_jpg(common_bg, ASSETS_DIR / "ui" / "common_table_background.jpg", (1400, int(1400 * im.height / im.width)), quality=86)

    save_png(DEMO_RES / "scoreboard.png", ASSETS_DIR / "ui" / "scoreboard.png", max_dim=900)
    save_png(DEMO_RES / "logo.png", ASSETS_DIR / "ui" / "logo.png", max_dim=720)
    save_png(DEMO_RES / "chat_background.png", ASSETS_DIR / "ui" / "chat_background.png", max_dim=900)
    save_png(DEMO_RES / "availableSpot.png", ASSETS_DIR / "ui" / "availableSpot.png", max_dim=320)

    # 3. 5-color pawns.
    for color in ("red", "blue", "green", "yellow", "black"):
        save_png(DEMO_RES / f"{color}Token.png", ASSETS_DIR / "tokens" / f"{color}Token.png", max_dim=160)

    # 4. 7 resource/item icons + UI & hint icons.
    icon_names = [
        "plant_icon.png", "animal_icon.png", "fungi_icon.png", "insect_icon.png",
        "feather_icon.png", "potion_icon.png", "scroll_icon.png",
        "settings_Icon.png", "fullTableIcon.png", "copyIcon.png", "refreshIcon.png",
        "connectingIcon.png", "connectionSuccessfulIcon.png", "connectionErrorIcon.png",
        "GUI_Icon.png", "TUI_Icon.png",
        "normal_GUI_Icon.png", "big_GUI_Icon.png", "huge_GUI_Icon.png",
        "slow_Animation_Speed_Icon.png", "normal_Animation_Speed_Icon.png", "fast_Animation_Speed_Icon.png",
        "collapseHandHint.png", "commonTableHInt.png", "EnterHint.png", "flipKeyboardHint.png",
        "KBObjectiveHint.png", "LeftMouseButton.png", "RightMouseButton.png",
        "navigateKeyboardHintHorizontal.png", "navigateKeyboardHintVertical.png", "toggleChatHint.png",
    ]
    for name in icon_names:
        src = DEMO_RES / name
        if src.is_file():
            save_png(src, ASSETS_DIR / "icons" / name, max_dim=160)

    # 5. 10 confetti sprites.
    for p in sorted(DEMO_RES.glob("*_Confetti.png")):
        save_png(p, ASSETS_DIR / "confetti" / p.name, max_dim=64)

    # 6. Generate assets.qrc.
    rel_files = sorted(
        p.relative_to(ASSETS_DIR).as_posix()
        for p in ASSETS_DIR.rglob("*")
        if p.is_file() and p.suffix.lower() in (".jpg", ".png")
    )
    qrc_lines = ['<RCC>', '    <qresource prefix="/assets">']
    for rel in rel_files:
        qrc_lines.append(f'        <file>{rel}</file>')
    qrc_lines.extend(['    </qresource>', '</RCC>', ''])
    (ASSETS_DIR / "assets.qrc").write_text("\n".join(qrc_lines), encoding="utf8")

    total_bytes = sum((ASSETS_DIR / rel).stat().st_size for rel in rel_files)
    print(f"IMPORTED: {len(rel_files)} files into {ASSETS_DIR} ({total_bytes / (1024 * 1024):.2f} MB)")
    for sub in ("cards", "ui", "tokens", "icons", "confetti"):
        sub_files = [ASSETS_DIR / rel for rel in rel_files if rel.startswith(sub + "/")]
        sub_mb = sum(p.stat().st_size for p in sub_files) / (1024 * 1024)
        print(f"  {sub:10s}: {len(sub_files):3d} files, {sub_mb:.2f} MB")


if __name__ == "__main__":
    verify_mappings()
    if "--verify-only" not in sys.argv:
        import_assets()
