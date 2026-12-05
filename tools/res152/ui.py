#!/usr/bin/env python3
"""Ресурсы участка ui: языки, юникод-шрифт, панорама главного меню из 1.5.2.

    python tools/res152/ui.py <корень проекта>

Берёт файлы из assets-1.5.2 и пишет в <корень>/resource. Повторный запуск
ничего не портит: свои ключи порта (которых нет в 1.5.2) сохраняются,
бренд меняется на C++ CRAFT.
"""
import os
import re
import shutil
import sys

ASSETS = r"C:\Users\Vlad\mc_reference\assets-1.5.2"

BRAND = "C++ CRAFT"

# строки порта, которых нет в 1.5.2 (добавляются, только если ключа ещё нет)
EXTRA = {
    "en_US": {
        "options.username": "Username",
        "options.username.title": "Player Name",
        "options.renderDistance.extreme": "Extreme",
        "options.rayTracing": "Ray Tracing",
        "key.sprint": "Sprint",
    },
    "ru_RU": {
        "options.username": "Имя игрока",
        "options.username.title": "Имя игрока",
        "options.renderDistance.extreme": "Огромная",
        "options.rayTracing": "Трассировка лучей",
        "key.sprint": "Бег",
    },
}


def brand(text):
    text = re.sub(r"Mojang( AB)?", BRAND, text)
    return re.sub(r"(?i)minecraft", BRAND, text)


def read_lines(path):
    with open(path, "r", encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n").split("\n")


def key_of(line):
    s = line.strip()
    if not s or s.startswith("#") or "=" not in s:
        return None
    return s.split("=", 1)[0]


def copy_if_changed(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst):
        with open(src, "rb") as a, open(dst, "rb") as b:
            if a.read() == b.read():
                return
    shutil.copyfile(src, dst)


def do_lang(res):
    src_dir = os.path.join(ASSETS, "lang")
    dst_dir = os.path.join(res, "lang")
    os.makedirs(dst_dir, exist_ok=True)

    with open(os.path.join(src_dir, "languages.txt"), "r", encoding="utf-8") as f:
        langs = f.read()
    with open(os.path.join(dst_dir, "languages.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(langs)

    for name in sorted(os.listdir(src_dir)):
        if not name.endswith(".lang"):
            continue
        code = name[:-5]
        lines = [brand(l) for l in read_lines(os.path.join(src_dir, name))]
        while lines and lines[-1] == "":
            lines.pop()
        keys = set(k for k in (key_of(l) for l in lines) if k)

        # ключи порта из текущего файла, которых нет в 1.5.2
        extra = []
        dst = os.path.join(dst_dir, name)
        if os.path.exists(dst):
            for l in read_lines(dst):
                k = key_of(l)
                if k and k not in keys:
                    extra.append(brand(l.strip()))
                    keys.add(k)
        for k, v in EXTRA.get(code, {}).items():
            if k not in keys:
                extra.append(k + "=" + v)
                keys.add(k)

        out = "\n".join(lines + extra) + "\n"
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(out)


def do_font(res):
    src_dir = os.path.join(ASSETS, "font")
    for name in sorted(os.listdir(src_dir)):
        if name.startswith("glyph_") or name in ("default.png", "alternate.png"):
            copy_if_changed(os.path.join(src_dir, name), os.path.join(res, "font", name))
    copy_if_changed(os.path.join(ASSETS, "font.txt"), os.path.join(res, "font.txt"))


def do_title(res):
    for i in range(6):
        rel = os.path.join("title", "bg", "panorama%d.png" % i)
        copy_if_changed(os.path.join(ASSETS, rel), os.path.join(res, rel))
    for rel in (os.path.join("gui", "gui.png"), os.path.join("gui", "background.png"),
                os.path.join("achievement", "bg.png"), os.path.join("gui", "slot.png")):
        copy_if_changed(os.path.join(ASSETS, rel), os.path.join(res, rel))


def main():
    if len(sys.argv) < 2:
        print("usage: ui.py <project root>")
        return 1
    res = os.path.join(sys.argv[1], "resource")
    do_lang(res)
    do_font(res)
    do_title(res)
    print("ui: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
