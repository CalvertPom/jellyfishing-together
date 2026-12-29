# -*- coding: utf-8 -*-
"""生成"抓水母"像素精灵：透明底 PNG + C 头文件 sprites.h

风格：纯黑底 + 1px 像素描边（分光棱镜悬浮虚像）。
  海绵宝宝 = 荧光黄绿方块；派大星 = 粉红五角星 + 酸橙绿紫斑沙滩短裤；
  抄网 = 捕蝶抄网（长竹柄 + 金属圆环 + 圆弧底软网袋 + 网格），网袋由固件弹簧摆角驱动；
  水母 6 色 × 收缩/舒张脉动帧（收缩上升、舒张下沉）× 触手摆动；
  背景：蝠鲼 4 帧拍翼、章鱼 3 帧喷水脉动、小鱼 3 帧 S 形摆尾（可成群）。
每个精灵 4x 超采样绘制后最近邻缩回 1x，得到干净的 1px 像素描边。
"""
import os
from PIL import Image, ImageDraw

OUT = r"C:\Users\Administrator\WorkBuddy\2026-12-21-21-22-57\cyber-jellyfish"
os.makedirs(OUT, exist_ok=True)
os.makedirs(os.path.join(OUT, "assets"), exist_ok=True)

S = 4  # 超采样倍数

# 调色板：0 = 透明
PAL = {
    0:  (0, 0, 0, 0),
    1:  (184, 255, 60, 255),   # Y 海绵宝宝 荧光黄绿
    2:  (104, 196, 42, 255),   # y 海绵暗纹/孔洞
    3:  (232, 251, 255, 255),  # W 白（眼睛/网兜/牙齿/裤腰）
    4:  (24, 84, 158, 255),    # B 瞳孔深蓝
    5:  (31, 227, 255, 255),   # C 青（水母/气泡/蝠鲼高光）
    6:  (46, 123, 255, 255),   # U 蓝（水母）
    7:  (255, 95, 200, 255),   # P 粉（水母/计分）
    8:  (69, 255, 140, 255),   # G 水草绿
    9:  (255, 154, 60, 255),   # O 橙（水母/火花/鱼侧线）
    10: (255, 146, 186, 255),  # K 派大星 亮粉描边 / 章鱼触手
    11: (214, 72, 132, 255),   # k 派大星 深粉填充
    12: (166, 214, 70, 255),   # L 沙滩短裤 酸橙绿
    13: (158, 92, 208, 255),   # V 短裤紫色斑点
    14: (232, 182, 92, 255),   # Z 竹竿 竹黄
    15: (150, 96, 44, 255),    # z 竹节深褐
    16: (86, 206, 255, 255),   # M 蝠鲼 蓝
    17: (255, 222, 96, 255),   # F 小鱼 黄
    18: (255, 198, 222, 255),  # H 派大星 浅粉高光
    19: (176, 116, 255, 255),  # Q 紫（水母/章鱼）
    20: (196, 255, 96, 255),   # T 黄绿（水母）
}
CH = {'.': 0, 'Y': 1, 'y': 2, 'W': 3, 'B': 4, 'C': 5, 'U': 6, 'P': 7, 'G': 8,
      'O': 9, 'K': 10, 'k': 11, 'L': 12, 'V': 13, 'Z': 14, 'z': 15, 'M': 16,
      'F': 17, 'H': 18, 'Q': 19, 'T': 20}


def nearest_idx(rgba):
    if rgba[3] < 8:
        return 0
    best, bd = 0, 1e9
    for k, c in PAL.items():
        if k == 0:
            continue
        d = sum((rgba[i] - c[i]) ** 2 for i in range(3))
        if d < bd:
            bd, best = d, k
    return best


def make(w, h, draw_fn):
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    def px(x, y, col):
        d.rectangle([x * S, y * S, (x + 1) * S - 1, (y + 1) * S - 1], fill=PAL[CH[col]])

    def line(pts, col, width=1):
        d.line([(p[0] * S + S // 2, p[1] * S + S // 2) for p in pts],
               fill=PAL[CH[col]], width=width * S)

    def rect(box, col, width=1):
        x0, y0, x1, y1 = box
        d.rectangle([x0 * S, y0 * S, x1 * S + S - 1, y1 * S + S - 1],
                    outline=PAL[CH[col]], width=width * S)

    def ellipse(box, col, width=1):
        x0, y0, x1, y1 = box
        d.ellipse([x0 * S, y0 * S, x1 * S + S - 1, y1 * S + S - 1],
                  outline=PAL[CH[col]], width=width * S)

    def poly(pts, col, width=1):
        line(pts + [pts[0]], col, width)

    def fillpoly(pts, col):
        d.polygon([(p[0] * S + S // 2, p[1] * S + S // 2) for p in pts], fill=PAL[CH[col]])

    def arc(box, start, end, col, width=1):
        d.arc([box[0] * S, box[1] * S, box[2] * S, box[3] * S], start, end,
              fill=PAL[CH[col]], width=width * S)

    draw_fn(px, line, rect, ellipse, poly, fillpoly, arc)
    small = im.resize((w, h), Image.NEAREST)
    data = []
    for yy in range(h):
        for xx in range(w):
            data.append(nearest_idx(small.getpixel((xx, yy))))
    return w, h, data, small


# ---------------- 海绵宝宝（两帧跑动：腿部/手臂摆动） ----------------
def spongebob(frame):
    W, H = 26, 32
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        poly([(3, 3), (22, 3), (23, 5), (23, 21), (22, 23), (3, 23), (2, 21), (2, 5)], 'Y')
        for (x, y) in [(5, 6), (10, 5), (17, 6), (21, 9), (5, 12), (20, 15), (6, 19), (18, 20), (12, 21)]:
            px(x, y, 'y'); px(x + 1, y, 'y')
        ellipse((6, 8, 12, 15), 'W'); ellipse((14, 8, 20, 15), 'W')
        ellipse((8, 10, 10, 13), 'B'); ellipse((16, 10, 18, 13), 'B')
        px(9, 10, 'W'); px(17, 10, 'W')
        for ex in (7, 15, 19):
            line([(ex, 6), (ex + 2, 5)], 'W')       # 睫毛
        line([(12, 13), (13, 15)], 'Y')
        arc((8, 14, 18, 21), 15, 165, 'W')
        rect((11, 19, 12, 20), 'W'); rect((14, 19, 15, 20), 'W')
        line([(4, 23), (9, 23)], 'W'); line([(17, 23), (22, 23)], 'W')
        rect((4, 24, 21, 27), 'W')
        line([(10, 25), (10, 27)], 'W'); line([(15, 25), (15, 27)], 'W')
        px(12, 25, 'P'); px(13, 26, 'P')           # 红领带
        if frame == 0:
            line([(8, 28), (6, 30)], 'Y'); line([(17, 28), (19, 30)], 'Y')
            ellipse((3, 29, 8, 31), 'W'); ellipse((18, 29, 23, 31), 'W')
            line([(2, 17), (0, 15)], 'Y'); line([(23, 17), (25, 14)], 'Y')
        else:
            line([(8, 28), (10, 30)], 'Y'); line([(17, 28), (15, 30)], 'Y')
            ellipse((8, 29, 13, 31), 'W'); ellipse((13, 29, 18, 31), 'W')
            line([(2, 17), (0, 19)], 'Y'); line([(23, 17), (25, 12)], 'Y')
    return make(W, H, draw)


# ---------------- 派大星：标准粉红五角星 + 酸橙绿紫斑沙滩短裤 ----------------
def patrick(frame):
    W, H = 26, 32
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        if frame == 0:
            lb, rb, la, ra = (4, 27), (22, 22), (1, 7), (24, 11)
        else:
            lb, rb, la, ra = (6, 22), (20, 27), (2, 11), (25, 7)
        star = [(13, 0), (16, 9), ra, (18, 15), rb, (13, 18), lb, (8, 15), la, (10, 9)]
        fillpoly(star, 'k')      # 深粉实体
        poly(star, 'K')          # 亮粉描边
        for (sx, sy) in ((12, 3), (14, 5), (11, 7), (16, 12), (9, 12), (13, 16)):
            px(sx, sy, 'H')      # 皮肤高光与斑点
        ellipse((8, 7, 12, 13), 'W'); ellipse((14, 7, 18, 13), 'W')
        ellipse((9, 9, 11, 12), 'B'); ellipse((15, 9, 17, 12), 'B')
        px(10, 9, 'W'); px(16, 9, 'W')
        line([(8, 6), (12, 5)], 'k'); line([(14, 5), (18, 6)], 'k')   # 粗眉毛
        arc((9, 12, 17, 19), 15, 165, 'W')
        line([(11, 17), (15, 17)], 'P'); px(13, 18, 'P')               # 笑嘴 + 舌头
        px(13, 15, 'k')                                                 # 肚脐
        fillpoly([(7, 18), (19, 18), (17, 25), (9, 25)], 'L')
        poly([(7, 18), (19, 18), (17, 25), (9, 25)], 'L')
        line([(7, 18), (19, 18)], 'W')                                  # 白裤腰
        line([(13, 19), (13, 25)], 'L')
        for (sx, sy) in ((9, 20), (16, 21), (11, 23), (15, 24), (13, 19)):
            px(sx, sy, 'V')                                             # 紫斑
    return make(W, H, draw)


# ---------------- 水母：收缩（扁伞、触手并拢）/ 舒张（圆伞、触手舒展）× 摆动 ----------------
def jelly(contract, wig, tone):
    W, H = 18, 22
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        if contract:
            arc((1, 2, 16, 13), 180, 360, tone)
            line([(1, 9), (16, 9)], tone)
            arc((4, 4, 13, 9), 185, 355, 'W')
            for x in (5, 9, 12): px(x, 6, 'P')
            base, length, spread = 10, 4, 0
        else:
            arc((2, 0, 15, 14), 180, 360, tone)
            line([(2, 10), (15, 10)], tone)
            arc((5, 2, 12, 10), 185, 355, 'W')
            for x in (5, 9, 12): px(x, 5, 'P')
            base, length, spread = 11, 6, 1
        for i, x in enumerate((4, 7, 10, 13)):
            pts = []
            for k in range(length):
                yy = base + k * 2
                dx = (1 if (k + wig + i) % 3 == 0 else (-1 if (k + wig + i) % 3 == 1 else 0)) * (1 + spread)
                dx += 1 if spread and i % 2 == 0 else (-1 if spread else 0)
                pts.append((x + dx, min(yy, 21)))
            line(pts, tone if i % 2 == 0 else 'C')
    return make(W, H, draw)


# ---------------- 蝠鲼：4 帧拍翼（翼上扬→平→下压→平） ----------------
# 真实蝠鲼靠胸鳍像鸟翼一样上下拍动；翼尖上下移动、翼展在上扬/下压时略收窄，
# 体盘中部保持稳定，头前一对头鳍、后方一条细长尾鞭。
def manta(frame):
    W, H = 44, 22
    TIP = [2, 10, 17, 10]          # 翼尖 y
    SPAN = [4, 1, 4, 1]           # 左翼尖 x（右翼尖 = 43 - x）
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        tip, L = TIP[frame], SPAN[frame]
        R = 43 - L
        mid = (tip + 10) // 2
        wing = [(L, tip), (11, mid), (17, 6), (22, 5), (27, 6), (33, mid), (R, tip),
                (36, 14), (27, 15), (22, 17), (17, 15), (8, 14)]
        poly(wing, 'M')
        line([(L + 3, tip + 1), (14, 9), (22, 8), (30, 9), (R - 3, tip + 1)], 'C')
        line([(22, 6), (22, 15)], 'C')                      # 背中脊
        # 头鳍（cephalic lobes）：随拍翼微微俯仰
        off = 0 if frame == 1 or frame == 3 else (1 if frame == 0 else -1)
        line([(18, 6), (15, 2 + off)], 'M'); line([(26, 6), (29, 2 + off)], 'M')
        # 尾鞭
        line([(22, 17), (22, 19), (23, 21)], 'M')
        px(18, 8, 'W'); px(26, 8, 'W'); px(19, 8, 'B'); px(25, 8, 'B')
    return make(W, H, draw)


# ---------------- 小鱼：3 帧 S 形身体波动 + 分叉尾摆（行波从头传到尾） ----------------
def fish(frame):
    W, H = 18, 10
    BEND = [-1, 0, 1]
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        b = BEND[frame]
        ellipse((2, 2, 12, 7), 'F')
        poly([(6, 2), (8, 0), (10, 2)], 'F')                # 背鳍
        line([(7, 7), (8, 9)], 'F')                          # 腹鳍
        # 侧线呈 S 形：头部几乎不动、越靠尾摆幅越大（真实鱼类行波）
        line([(3, 4), (6, 4), (9, 4 + b), (12, 4 + 2 * b)], 'O')
        # 分叉尾鳍整体随相位上下摆
        ty = 4 + 2 * b
        line([(12, 4), (17, ty - 3)], 'F')
        line([(17, ty - 3), (15, ty)], 'F')
        line([(15, ty), (17, ty + 3)], 'F')
        line([(17, ty + 3), (12, 4)], 'F')
        line([(8, 6), (10, 7 + (1 if b > 0 else 0))], 'O')  # 胸鳍
        px(5, 3, 'W'); px(5, 4, 'B')
    return make(W, H, draw)


# ---------------- 章鱼：3 帧喷水推进（膨胀吸水→过渡→收缩喷射） ----------------
# 现实章鱼：外套膜膨胀吸水、触手舒展近乎停住；收缩时把水从漏斗喷出，
# 8 条触手并拢成流线束拖在身后，身体猛地前窜，然后重新膨胀。
def octopus(frame):
    W, H = 26, 24
    MANTLE = [(5, 0, 20, 14), (7, 0, 18, 13), (9, 0, 16, 11)]
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        ellipse(MANTLE[frame], 'Q')
        arc((8, 2, 17, 11), 185, 355, 'K')                  # 外套膜高光
        if frame == 2:
            line([(9, 6), (11, 6)], 'W'); line([(14, 6), (16, 6)], 'W')  # 喷射时眯眼
        else:
            ellipse((9, 6, 12, 9), 'W'); ellipse((14, 6, 17, 9), 'W')
            px(10, 7, 'B'); px(15, 7, 'B'); px(10, 7, 'W')
        base = [13, 12, 11][frame]
        spread = [1.0, 0.55, 0.10][frame]                    # 收缩时触手向中心收束
        for i in range(8):
            x0 = 4 + i * 2
            pts = []
            for k in range(6):
                yy = base + k * 2
                dx = (x0 - 12.5) * spread * 0.36
                dx += ((k + frame + i) % 3 - 1) * (1 if frame < 2 else 0.6)
                if frame == 2:
                    dx += 2                                   # 整束被水流带向后方
                pts.append((x0 + dx, min(yy, 23)))
            line(pts, 'Q' if i % 2 == 0 else 'K')
        for (sx, sy) in ((6, 15), (11, 18), (16, 15), (19, 20)):
            px(sx, sy, 'K')                                   # 吸盘
        if frame == 2:
            for (sx, sy) in ((1, 9), (0, 11), (2, 7), (1, 13)):
                px(sx, sy, 'C')                               # 漏斗喷出的水流
    return make(W, H, draw)


def bubble():
    W, H = 6, 6
    def draw(px, line, rect, ellipse, poly, fillpoly, arc):
        ellipse((0, 0, 5, 5), 'C')
        px(1, 1, 'W')
    return make(W, H, draw)


SPR = {}
for fr in range(2):
    SPR['spongebob_%d' % fr] = spongebob(fr)
    SPR['patrick_%d' % fr] = patrick(fr)
for fr in range(4):
    SPR['manta_%d' % fr] = manta(fr)
for fr in range(3):
    SPR['fish_%d' % fr] = fish(fr)
    SPR['octopus_%d' % fr] = octopus(fr)
TONES = {'cyan': 'C', 'blue': 'U', 'pink': 'P', 'orange': 'O', 'purple': 'Q', 'lime': 'T'}
for tname, tone in TONES.items():
    for contract in (0, 1):
        for wig in (0, 1):
            SPR['j_%s_%d' % (tname, contract * 2 + wig)] = jelly(contract, wig, tone)
SPR['bubble'] = bubble()

# ---------- 透明底精灵表 PNG（8 倍放大） ----------
SCALE = 8
items = [(k, k) for k in SPR]
pad = 2
cw = max(w for (w, h, d, im) in SPR.values()) * SCALE + pad * 2 * SCALE
ch = max(h for (w, h, d, im) in SPR.values()) * SCALE + 3 * SCALE
per_row = 6
rows = (len(items) + per_row - 1) // per_row
sheet = Image.new("RGBA", (cw * per_row, ch * rows), (0, 0, 0, 0))
for i, (name, _) in enumerate(items):
    w, h, d, im = SPR[name]
    big = im.resize((w * SCALE, h * SCALE), Image.NEAREST)
    x = (i % per_row) * cw + pad * SCALE
    y = (i // per_row) * ch + 2 * SCALE
    sheet.alpha_composite(big, (x, y))
sheet.save(os.path.join(OUT, 'assets', '像素精灵-透明底.png'))

# ---------- C 头文件 ----------
def rgb565(c):
    r, g, b = c[0] >> 3, c[1] >> 2, c[2] >> 3
    return (r << 11) | (g << 5) | b


def be(v):
    return ((v >> 8) & 0xFF) | ((v << 8) & 0xFF00)


lines = ['#pragma once', '#include <stdint.h>',
         '// 自动生成，请勿手改：gen_sprites.py -> 像素精灵（索引 0 = 透明）', '']
lines.append('static const uint16_t SPR_PALETTE[%d] = {' % len(PAL))
for k in sorted(PAL):
    lines.append('  0x%04X,' % (be(rgb565(PAL[k])) if k else 0))
lines.append('};')
lines.append('')
for name, (w, h, data, im) in SPR.items():
    var = name.upper() + '_SPR'
    lines.append('#define %s_W %d' % (var, w))
    lines.append('#define %s_H %d' % (var, h))
    lines.append('static const uint8_t %s[%d] = {' % (var, w * h))
    for y in range(h):
        row = data[y * w:(y + 1) * w]
        lines.append('  ' + ','.join(str(v) for v in row) + ',')
    lines.append('};')
    lines.append('')
out_hdr = os.path.join(OUT, 'JellyFishing', 'sprites.h') if os.path.isdir(os.path.join(OUT, 'JellyFishing')) else os.path.join(OUT, 'sprites.h')
open(out_hdr, 'w').write('\n'.join(lines))

print('sprites:', len(SPR))
for name, (w, h, d, im) in SPR.items():
    filled = sum(1 for v in d if v)
    print('  %-16s %dx%d  non-empty=%d' % (name, w, h, filled))

# ---------- 游戏画面预览（纯黑底 3 倍放大；抄网与固件 drawNet 同款画法） ----------
import math
SC = 3
scene = Image.new("RGB", (240 * SC, 240 * SC), (0, 0, 0))
sd = ImageDraw.Draw(scene)


def sput(name, x, y, flip=False):
    w, h, data, im = SPR[name]
    if flip:
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
    big = im.resize((w * SC, h * SC), Image.NEAREST)
    scene.paste(big.convert("RGB"), (int(x) * SC, int(y) * SC), big)


def sline(pts, color, width=1):
    sd.line([(int(x * SC), int(y * SC)) for x, y in pts], fill=color[:3], width=width * SC)


def scircle(cx, cy, r, color):
    sd.ellipse([(cx-r)*SC, (cy-r)*SC, (cx+r)*SC, (cy+r)*SC], outline=color[:3], width=SC)


for i, bx in enumerate((10, 30, 118, 210, 230)):
    top = 148 + (i % 3) * 18
    pts = []
    for y in range(239, top, -3):
        k = (239 - y) / (239 - top)
        pts.append((bx + math.sin(i * 1.7 + k * 2.2) * 7 * k, y))
    sline(pts, PAL[8])
for (bx, by) in ((28, 40), (212, 64), (96, 28), (150, 92), (228, 120), (60, 76), (186, 36)):
    scircle(bx, by, 2, PAL[5])
# 上方飘过的背景鱼：蝠鲼拍翼中间帧、章鱼膨胀帧、一小群错落的小鱼
sput('manta_1', 96, 26)
sput('octopus_0', 18, 72)
for (fx, fy, fr) in ((176, 56, 0), (194, 62, 1), (210, 52, 2), (228, 66, 0)):
    sput('fish_%d' % fr, fx, fy)
# 水母潮（中下高度：站着够得着 / 跳起来够得着）
for name, x, y in (('j_cyan_2', 36, 132), ('j_orange_0', 92, 156),
                   ('j_purple_1', 146, 140), ('j_lime_3', 196, 168),
                   ('j_blue_0', 122, 178), ('j_pink_2', 62, 160)):
    sput(name, x, y)

# 捕蝶抄网：长竹柄 + 金属圆环 + 圆弧底软网袋；袋角由固件弹簧摆角给出
def snet(hx, hy, ang, bagang):
    a = math.radians(ang)
    def P(u, v):
        return (hx + u * math.cos(a) - v * math.sin(a), hy + u * math.sin(a) + v * math.cos(a))
    ROD, HR, DEP = 26, 7, 13
    for v in (0, 1):
        sline([P(0, v), P(ROD, v)], PAL[14])
    for u in (8, 16, 24):
        sline([P(u, -1), P(u, 2)], PAL[15])
    cx, cy = P(ROD + 1, 0)
    ring = [P(ROD + 1 + 3 * math.cos(k * math.pi / 12), HR * math.sin(k * math.pi / 12))
            for k in range(25)]
    sline(ring, PAL[3])
    b = math.radians(bagang)
    def B(u, v):
        return (cx + u * math.cos(b) - v * math.sin(b), cy + u * math.sin(b) + v * math.cos(b))
    sline([B(0, -HR), B(DEP, -3)], PAL[3])
    sline([B(0, HR), B(DEP, 3)], PAL[3])
    sline([B(DEP, -3), B(DEP + 2, -2), B(DEP + 3, 0), B(DEP + 2, 2), B(DEP, 3)], PAL[3])
    for u, half in ((4, 5.5), (9, 3.8)):
        sline([B(u, -half), B(u, half)], PAL[3])
    sline([B(0, 0), B(DEP, 0)], PAL[3])
    sline([B(0, -3.5), B(DEP, -1.5)], PAL[3])
    sline([B(0, 3.5), B(DEP, 1.5)], PAL[3])
    return B(DEP * 0.62, 0)

# 手臂：从肩连到握杆的手（捕捉姿势）
sput('spongebob_1', 56, 196)
sput('patrick_0', 158, 196, flip=True)
sline([(56 + 18, 196 + 9), (56 + 20, 206)], PAL[1], 2)
sline([(158 + 8, 196 + 9), (158 + 6, 206)], PAL[10], 2)
snet(56 + 20, 206, -150, 112)     # 朝右跑：竿举在身后，网袋重力下垂并向后飘
snet(158 + 6, 206, -30, 68)      # 朝左跑：镜像

F = {0:[7,5,5,5,7],1:[2,6,2,2,7],2:[7,1,7,4,7],3:[7,1,7,1,7],4:[5,5,7,1,1],
     5:[7,4,7,1,7],6:[7,4,7,5,7],7:[7,1,2,2,2],8:[7,5,7,5,7],9:[7,5,7,1,7]}
def digits(n, x, y, color):
    for k, d in enumerate((n//10, n%10)):
        for r in range(5):
            for c in range(3):
                if F[d][r] & (4 >> c):
                    sd.rectangle([(x+(k*4+c)*2)*SC, (y+r*2)*SC,
                                  (x+(k*4+c)*2+1)*SC, (y+r*2+1)*SC], fill=color[:3])
digits(3, 8, 8, PAL[1]); digits(5, 214, 8, PAL[7])
scene.save(os.path.join(OUT, 'assets', '游戏画面预览.png'))
scene.resize((240, 240), Image.NEAREST).save(os.path.join(OUT, 'assets', '屏幕实际画面.png'))
