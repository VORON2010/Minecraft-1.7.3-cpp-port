#!/usr/bin/env python3
"""Ресурсы участка redstone: атлас блоков 256x512 и текстуры редстоун-обновления 1.5.2.

    python tools/res152/redstone.py <корень проекта>

terrain.png дорастает до 32 строк ячеек (256..511 - новые строки), в свободные ячейки
кладутся текстуры блоков 1.5.2, в items.png - иконки предметов. Копируются GUI воронки
и текстуры сундука-ловушки. Повторный запуск ничего не портит.

Раскладка ячеек должна совпадать с src/world/level/tile/TerrainCells152.h.
"""
import os
import shutil
import sys

from PIL import Image

ASSETS = r"C:\Users\Vlad\mc_reference\assets-1.5.2"

TERRAIN_ROWS = 32

# ячейка terrain.png -> textures/blocks/<имя>.png
TERRAIN = {
    187: "hopper",
    188: "hopper_top",
    189: "hopper_inside",
    190: "comparator",
    191: "comparator_lit",
    217: "dropper_front",
    218: "dropper_front_vertical",
    219: "dispenser_front_vertical",
    220: "daylightDetector_top",
    221: "daylightDetector_side",
    233: "activatorRail",
    234: "activatorRail_powered",
    235: "blockRedstone",
    236: "commandBlock",
    256: "netherquartz",
    257: "quartzblock_side",
    258: "quartzblock_top",
    259: "quartzblock_bottom",
    260: "quartzblock_chiseled",
    261: "quartzblock_chiseled_top",
    262: "quartzblock_lines",
    263: "quartzblock_lines_top",
}

# ячейка gui/items.png -> textures/items/<имя>.png
ITEMS = {
    193: "hopper",
    194: "comparator",
    195: "minecartHopper",
    196: "minecartTnt",
    197: "netherquartz",
}

# файлы как есть: путь в assets -> путь в resource
COPY = {
    "gui/hopper.png": "gui/hopper.png",
    "item/chests/trap_small.png": "item/chests/trap_small.png",
    "item/chests/trap_large.png": "item/chests/trap_large.png",
}


def paste_cells(atlas, cells, folder, min_rows):
    tile = atlas.width // 16
    rows = max(atlas.height // tile, min_rows)
    if rows * tile != atlas.height:
        grown = Image.new("RGBA", (atlas.width, rows * tile), (0, 0, 0, 0))
        grown.paste(atlas, (0, 0))
        atlas = grown
    for cell, name in sorted(cells.items()):
        src = Image.open(os.path.join(ASSETS, "textures", folder, name + ".png")).convert("RGBA")
        # анимированные ленты берём первым кадром
        src = src.crop((0, 0, src.width, src.width))
        if src.width != tile:
            src = src.resize((tile, tile), Image.NEAREST)
        x = (cell % 16) * tile
        y = (cell // 16) * tile
        atlas.paste(src, (x, y, x + tile, y + tile))
    return atlas


def update_atlas(path, cells, folder, min_rows):
    atlas = Image.open(path).convert("RGBA")
    out = paste_cells(atlas, cells, folder, min_rows)
    if out.size != atlas.size or out.tobytes() != atlas.tobytes():
        out.save(path)
        print("updated", path, out.size)


def copy_if_changed(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst):
        with open(src, "rb") as a, open(dst, "rb") as b:
            if a.read() == b.read():
                return
    shutil.copyfile(src, dst)
    print("copied", dst)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    res = os.path.join(sys.argv[1], "resource")
    update_atlas(os.path.join(res, "terrain.png"), TERRAIN, "blocks", TERRAIN_ROWS)
    update_atlas(os.path.join(res, "gui", "items.png"), ITEMS, "items", 16)
    for src, dst in COPY.items():
        copy_if_changed(os.path.join(ASSETS, src), os.path.join(res, dst))


if __name__ == "__main__":
    main()
