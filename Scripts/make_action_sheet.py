"""Puts the pictures of the action test (-NFActionTest, Scripts/test_actions.ps1) on sheets.

  python Scripts/make_action_sheet.py <label> [--before <label>] [--only a,b]

Per action two rows of five: the player's camera on top, the side camera below. With --before the older run's two rows come
first, so before and after sit one above the other. One sheet per group of actions, in Saved/Screenshots/ActionTest/sheets,
plus overview_<label>.jpg: every action at its middle moment, the player's view beside the side view.
"""
import argparse
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Screenshots", "ActionTest")
GROUPS = {  # the order of FPSActionTest.cpp
    "camera": ["idle", "move", "sprint", "crouch", "aim", "crouchaim", "look", "wall", "room", "stairs", "climb"],
    "weapons": ["fire", "reload", "switch", "throw"],
    "moves": ["dive", "slide", "shoulder", "vault"],
    "body": ["hit", "death"],
    "hud": ["hud"],  # mission pictures, from Scripts/Mission/test_mission.ps1 -Mode Play: the HUD only shows in a mission
}
W, H = 320, 180
LABEL = 150


def font(size):
    for name in ("arialbd.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def picture(run, action, frame, view):
    path = os.path.join(ROOT, run, f"{action}_{frame}_{view}.png")
    if not os.path.exists(path):
        return None
    return Image.open(path).convert("RGB").resize((W, H), Image.LANCZOS)


def rows_for(action, runs):
    """(caption, [5 pictures]) for each run and view that has pictures."""
    rows = []
    for run in runs:
        for view in ("player", "side"):
            pics = [picture(run, action, f, view) for f in range(5)]
            if any(pics):
                rows.append((f"{action}\n{run}\n{view}", pics))
    return rows


def sheet(name, actions, runs):
    rows = []
    for action in actions:
        found = rows_for(action, runs)
        if found:
            rows += found + [None]  # a gap after each action
    if not rows:
        return None
    gap = 14
    height = sum(H if r else gap for r in rows)
    img = Image.new("RGB", (LABEL + 5 * W, height), (18, 18, 20))
    draw = ImageDraw.Draw(img)
    big, small = font(20), font(15)
    y = 0
    for row in rows:
        if row is None:
            y += gap
            continue
        caption, pics = row
        action, run, view = caption.split("\n")
        draw.text((10, y + 12), action, fill=(255, 210, 90), font=big)
        draw.text((10, y + 44), run, fill=(230, 230, 230), font=small)
        draw.text((10, y + 66), view, fill=(150, 170, 190), font=small)
        for i, pic in enumerate(pics):
            if pic:
                img.paste(pic, (LABEL + i * W, y))
            else:
                draw.text((LABEL + i * W + 10, y + 80), "no picture", fill=(200, 80, 80), font=small)
        y += H
    out_dir = os.path.join(ROOT, "sheets")
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, f"{name}_{'_vs_'.join(reversed(runs))}.jpg")
    img.save(out, quality=85)
    return out


def overview(run, frame=2, columns=3):
    """One cell per action: the player's view and the side view at the same moment."""
    cells = []
    for actions in GROUPS.values():
        for action in actions:
            source = run if action != "hud" else f"{run}_hud"
            pics = [picture(source, action, frame, view) for view in ("player", "side")]
            if pics[0]:
                cells.append((action, pics))
    if not cells:
        return None
    caption = 28
    rows = (len(cells) + columns - 1) // columns
    img = Image.new("RGB", (columns * 2 * W + (columns - 1) * 10, rows * (H + caption)), (18, 18, 20))
    draw = ImageDraw.Draw(img)
    for i, (action, (player, side)) in enumerate(cells):
        x, y = (i % columns) * (2 * W + 10), (i // columns) * (H + caption)
        draw.text((x + 6, y + 4), f"{action}   (left: player's camera, right: from the side)" if side else f"{action}   (in a mission)",
                  fill=(255, 210, 90), font=font(16))
        img.paste(player, (x, y + caption))
        if side:
            img.paste(side, (x + W, y + caption))
    out = os.path.join(ROOT, "sheets", f"overview_{run}.jpg")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    img.save(out, quality=85)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("label")
    parser.add_argument("--before")
    parser.add_argument("--only", default="")
    args = parser.parse_args()
    runs = [args.before, args.label] if args.before else [args.label]
    only = set(filter(None, args.only.split(",")))
    for group, actions in GROUPS.items():
        actions = [a for a in actions if not only or a in only]
        out = sheet(group, actions, runs)
        if out:
            print(f"sheet: {os.path.normpath(out)}")
    if not args.before:
        out = overview(args.label)
        if out:
            print(f"sheet: {os.path.normpath(out)}")


if __name__ == "__main__":
    main()
