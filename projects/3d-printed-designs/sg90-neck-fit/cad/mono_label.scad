// ============================================================================
// mono_label.scad — Deterministic OS-Independent Monoline Block Lettering
// Adapted for 0.40 mm nozzle / Classic wall generator (stroke >= 0.86 mm)
// Inspired by OpenToy ModMount v0.2 monoline lettering conventions.
// Units: mm
// ============================================================================

module _bar2d(x0, y0, x1, y1) {
    if (x1 > x0 && y1 > y0)
        translate([x0, y0]) square([x1 - x0, y1 - y0]);
}

module _dseg2d(x0, y0, x1, y1, d) {
    hull() {
        translate([x0, y0]) circle(d = d, $fn = 20);
        translate([x1, y1]) circle(d = d, $fn = 20);
    }
}

module _xseg2d(x0, y0, x1, y1, s) {
    hull() {
        translate([x0, y0]) square([s, s], center = true);
        translate([x1, y1]) square([s, s], center = true);
    }
}

function mono_cw(ch, std_w, sw) =
    (ch == " ") ? std_w * 0.44 :
    (ch == ".") ? sw * 1.15 :
    (ch == "-") ? std_w * 0.72 :
    (ch == "I" || ch == "1") ? max(sw * 1.65, std_w * 0.68) :
    (ch == "M" || ch == "W") ? std_w * 1.24 :
    (ch == "N") ? std_w * 1.10 :
    std_w;

function mono_str_w(txt, idx, std_w, sw, gap) =
    (idx >= len(txt)) ? 0.0 :
    mono_cw(txt[idx], std_w, sw) +
    ((idx + 1 < len(txt)) ? (gap + mono_str_w(txt, idx + 1, std_w, sw, gap)) : 0.0);

function mono_char_x(txt, target, std_w, sw, gap, cur = 0) =
    (cur >= target) ? 0.0 :
    mono_cw(txt[cur], std_w, sw) + gap + mono_char_x(txt, target, std_w, sw, gap, cur + 1);

module mono_glyph_2d(ch, w, h, sw) {
    ym = (h - sw) / 2.0;
    yt = h - sw;
    xr = w - sw;

    if (ch == " ") {
    } else if (ch == "A") {
        yma = ym * 0.85;
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h); _bar2d(0, yt, w, h); _bar2d(0, yma, w, yma + sw);
    } else if (ch == "B") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w - sw * 0.2, h); _bar2d(0, ym, w - sw * 0.2, ym + sw);
        _bar2d(0, 0, w - sw * 0.2, sw); _bar2d(xr, ym + sw * 0.3, w, h - sw * 0.2); _bar2d(xr, sw * 0.2, w, ym + sw * 0.7);
    } else if (ch == "C") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, 0, w, sw);
    } else if (ch == "D") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w - sw * 0.4, h); _bar2d(0, 0, w - sw * 0.4, sw);
        _bar2d(xr, sw * 0.4, w, h - sw * 0.4);
        _dseg2d(w - sw * 0.7, h - sw * 0.5, w - sw * 0.5, h - sw * 0.7, sw);
        _dseg2d(w - sw * 0.7, sw * 0.5, w - sw * 0.5, sw * 0.7, sw);
    } else if (ch == "E") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, ym, w - sw * 0.2, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "F") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, ym, w - sw * 0.25, ym + sw);
    } else if (ch == "G") {
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, 0, w, sw);
        _bar2d(xr, 0, w, ym + sw); _bar2d(w * 0.45, ym, w, ym + sw);
    } else if (ch == "H") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h); _bar2d(0, ym, w, ym + sw);
    } else if (ch == "I") {
        _bar2d((w - sw) / 2, 0, (w + sw) / 2, h); _bar2d(0, yt, w, h); _bar2d(0, 0, w, sw);
    } else if (ch == "K") {
        _bar2d(0, 0, sw, h);
        _xseg2d(sw * 0.6, ym + sw * 0.5, w - sw * 0.44, h - sw * 0.44, sw * 0.86);
        _xseg2d(sw * 0.6, ym + sw * 0.5, w - sw * 0.44, sw * 0.44, sw * 0.86);
    } else if (ch == "L") {
        _bar2d(0, 0, sw, h); _bar2d(0, 0, w, sw);
    } else if (ch == "M") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h);
        _dseg2d(sw * 0.55, h - sw * 0.5, w / 2, ym + sw * 0.35, sw * 0.92);
        _dseg2d(w - sw * 0.55, h - sw * 0.5, w / 2, ym + sw * 0.35, sw * 0.92);
    } else if (ch == "N") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h);
        _dseg2d(sw * 0.55, h - sw * 0.5, w - sw * 0.55, sw * 0.5, sw * 0.92);
    } else if (ch == "O" || ch == "0") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h); _bar2d(0, yt, w, h); _bar2d(0, 0, w, sw);
    } else if (ch == "P") {
        ymp = ym * 0.86;
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, ymp, w, ymp + sw); _bar2d(xr, ymp, w, h);
    } else if (ch == "R") {
        ymr = ym * 0.90;
        _bar2d(0, 0, sw, h); _bar2d(0, yt, w, h); _bar2d(0, ymr, w, ymr + sw); _bar2d(xr, ymr, w, h);
        _xseg2d(w * 0.5, ymr + sw * 0.42, w - sw * 0.44, sw * 0.44, sw * 0.86);
    } else if (ch == "S") {
        _bar2d(0, yt, w, h); _bar2d(0, ym, sw, h); _bar2d(0, ym, w, ym + sw); _bar2d(xr, 0, w, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "T") {
        _bar2d(0, yt, w, h); _bar2d((w - sw) / 2, 0, (w + sw) / 2, h);
    } else if (ch == "U") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h); _bar2d(0, 0, w, sw);
    } else if (ch == "V") {
        _dseg2d(sw * 0.5, h - sw * 0.5, w / 2, sw * 0.5, sw * 0.92);
        _dseg2d(w - sw * 0.5, h - sw * 0.5, w / 2, sw * 0.5, sw * 0.92);
    } else if (ch == "W") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h);
        _dseg2d(sw * 0.55, sw * 0.5, w / 2, ym + sw * 0.3, sw * 0.92);
        _dseg2d(w - sw * 0.55, sw * 0.5, w / 2, ym + sw * 0.3, sw * 0.92);
    } else if (ch == "X") {
        _xseg2d(sw * 0.44, sw * 0.44, w - sw * 0.44, h - sw * 0.44, sw * 0.84);
        _xseg2d(sw * 0.44, h - sw * 0.44, w - sw * 0.44, sw * 0.44, sw * 0.84);
    } else if (ch == "Y") {
        _bar2d((w - sw) / 2, 0, (w + sw) / 2, ym + sw * 0.6);
        _dseg2d(sw * 0.5, h - sw * 0.5, w / 2, ym + sw * 0.4, sw * 0.92);
        _dseg2d(w - sw * 0.5, h - sw * 0.5, w / 2, ym + sw * 0.4, sw * 0.92);
    } else if (ch == "1") {
        _bar2d((w - sw) / 2, 0, (w + sw) / 2, h); _bar2d(0, 0, w, sw); _bar2d(0, yt - sw * 0.15, (w + sw) / 2, h);
    } else if (ch == "2") {
        _bar2d(0, yt, w, h); _bar2d(xr, ym, w, h); _bar2d(0, ym, w, ym + sw); _bar2d(0, 0, sw, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "3") {
        _bar2d(0, yt, w, h); _bar2d(sw * 0.3, ym, w, ym + sw); _bar2d(0, 0, w, sw); _bar2d(xr, 0, w, h);
    } else if (ch == "4") {
        _bar2d(0, ym, sw, h); _bar2d(0, ym, w, ym + sw); _bar2d(xr, 0, w, h);
    } else if (ch == "5") {
        _bar2d(0, yt, w, h); _bar2d(0, ym, sw, h); _bar2d(0, ym, w, ym + sw); _bar2d(xr, 0, w, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "6") {
        _bar2d(0, yt, w, h); _bar2d(0, 0, sw, h); _bar2d(0, ym, w, ym + sw); _bar2d(xr, 0, w, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "7") {
        _bar2d(0, yt, w, h); _bar2d(xr, 0, w, h);
    } else if (ch == "8") {
        _bar2d(0, 0, sw, h); _bar2d(xr, 0, w, h); _bar2d(0, yt, w, h); _bar2d(0, ym, w, ym + sw); _bar2d(0, 0, w, sw);
    } else if (ch == "9") {
        _bar2d(0, yt, w, h); _bar2d(0, ym, sw, h); _bar2d(0, ym, w, ym + sw); _bar2d(xr, 0, w, h); _bar2d(0, 0, w, sw);
    } else if (ch == ".") {
        _bar2d(0, 0, w, sw * 1.15);
    } else if (ch == "-") {
        _bar2d(0, ym, w, ym + sw);
    } else if (ch == "+") {
        _bar2d(0, ym, w, ym + sw); _bar2d((w - sw) / 2, ym - (w - sw) / 2, (w + sw) / 2, ym + sw + (w - sw) / 2);
    }
}

module mono_text_2d(txt, cap_h = 3.8, std_w = 2.4, sw = 0.88, gap = 0.55) {
    tot_w = mono_str_w(txt, 0, std_w, sw, gap);
    translate([-tot_w / 2.0, -cap_h / 2.0])
        for (i = [0 : len(txt) - 1])
            translate([mono_char_x(txt, i, std_w, sw, gap), 0])
                mono_glyph_2d(txt[i], mono_cw(txt[i], std_w, sw), cap_h, sw);
}

module mono_emboss_top(txt, x, y, z_surf, cap_h = 3.8, std_w = 2.4, sw = 0.88, gap = 0.55, relief = 0.60, rot_deg = 0) {
    translate([x, y, z_surf - 0.08])
        rotate([0, 0, rot_deg])
            linear_extrude(height = relief + 0.08, convexity = 6)
                mono_text_2d(txt, cap_h, std_w, sw, gap);
}

module mono_deboss_top(txt, x, y, z_surf, cap_h = 4.4, std_w = 2.8, sw = 0.80, gap = 0.60, depth = 0.40, rot_deg = 0) {
    translate([x, y, z_surf - depth])
        rotate([0, 0, rot_deg])
            linear_extrude(height = depth + 0.12, convexity = 6)
                mono_text_2d(txt, cap_h, std_w, sw, gap);
}
