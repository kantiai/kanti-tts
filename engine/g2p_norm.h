/* Numbers, prices, times, units and abbreviations (12,500; 5 km; 7 am; Dec 22; U.S.; Plan B),
 * phone numbers, initials, weekdays, St., 30s, Roman numerals, codes, operators, ratios, dates,
 * fractions, web/mail/file/network addresses. Included by g2p.c after g2p_ctx.h. C99, zero malloc. */

/* After a number. "_" = space, "!" = no plural s. */
static const char CX_UNITS[] ESP_G2P_PROGMEM =
    "km=kilometer kg=kilogram g=gram mg=milligram lb=pound lbs=pound oz=ounce ml=milliliter mL=milliliter L=liter "
    "cm=centimeter mm=millimeter m=meter ft=feet! yd=yard yds=yard mi=mile gal=gallon "
    "mA=milliamp s=second W=watt kW=kilowatt MW=megawatt V=volt kV=kilovolt "
    "kWh=kilowatt_hour min=minute mins=minute sec=second secs=second hr=hour hrs=hour ms=millisecond "
    "dB=decibel kB=kilobyte TB=terabyte kcal=kilocalorie "
    "Mbps=megabits_per_second! Gbps=gigabits_per_second! ";
/* Written short, a month or a day is the start of its name: Sept, Thurs. A, B: days (A is also an ordinary word). */
static const char CX_DATES[] ESP_G2P_PROGMEM =
    "Asaturday sunday Bmonday tuesday wednesday thursday friday "
    "Mjanuary february march april june july august september october november december.";
/* A single letter behind one of these is a label: "Grade A", "plan B." */
static const char CX_LABEL[] ESP_G2P_PROGMEM =
    "Aa an grade plan vitamin group type section part class point option team appendix exhibit hepatitis side unit room level gate door.";
/* The older normaliser's own titles and rates, as tables (smaller than its strcmp chains; same words). */
static const char CX_TITLES[] ESP_G2P_PROGMEM =
    "dr=doctor mr=mister mrs=missus prof=professor jr=junior sr=senior vs=versus etc=et_cetera ok=okay okay=okay blvd=boulevard sgt=sergeant ltd=limited ";
static const char CX_RATES[] ESP_G2P_PROGMEM =
    "MHz=megahertz kHz=kilohertz GHz=gigahertz Hz=hertz KB=kilobytes MB=megabytes GB=gigabytes mph=miles_per_hour hrs=hours lb=pound lbs=pounds ";

/* Roman numerals: "A" before lone I, "B" before others, "K" monarchs/popes (the eighth). */
static const char CX_ROMAN[] ESP_G2P_PROGMEM =
    "Awar part chapter act phase stage volume type division Bclass grade section title book level bowl article appendix "
    "scene episode series season lesson unit figure table symphony mark apollo "
    "Khenry elizabeth charles george edward richard william james louis paul john benedict pius leo gregory urban innocent clement "
    "alexander nicholas napoleon frederick philip peter catherine francis ivan mary anne victoria.";

static const char CX_TLDS[] ESP_G2P_PROGMEM =
    "Acom org net edu gov io ai co uk us eu de fr ca au jp cn in nl ch it es br dev app site cloud info xyz gg tv me.";

static const char CX_EXTS[] ESP_G2P_PROGMEM =
    "Atxt md csv json yml yaml xml html css js ts py rs go cpp java swift sh sql "
    "pdf doc docx xlsx png jpg jpeg svg mp3 mp4 wav zip tar gz exe wasm iso apk conf cfg ini env log.";

static const char CX_ADDR_SPELL[] ESP_G2P_PROGMEM =
    "Aio ai uk us eu co edu exe api cli sdk url sql ssh env ini iso py www sh etc.";

static const char CX_ADDR_SYM[] ESP_G2P_PROGMEM =
    "/=slash \\=backslash .=dot @=at -=dash _=underscore +=plus ~=tilde :=colon ?=question_mark ==equals &=and #=hash %=percent ";

/* Date and time prepositions: B = time-only (at/around), C = both, A = date-only. */
static const char CX_DPREP[] ESP_G2P_PROGMEM =
    "Bat around Cby until from since before after Aon to due shipped covers.";

/* Say the entry for the n letters at w (case matters). Returns 0 when there is none. */
static G2P_NOINLINE int cx_say(g2p_out_t *o, const char *p, const char *w, int n, int plural) {
    char c, b[16];
    int i;
    for (; ESP_G2P_READ_U8(p); p++) {
        for (i = 0; i < n && w[i] == (char)ESP_G2P_READ_U8(p + i); ) i++;
        if (i == n && ESP_G2P_READ_U8(p + i) == '=') {
            for (p += i + 1, i = 0; ; p++) {
                c = (char)ESP_G2P_READ_U8(p);
                if (c >= 'a') { b[i++] = c; continue; }
                if (c == ' ' && plural) b[i++] = 's';
                b[i] = 0; i = 0;
                emit_word(o, b);
                if (c != '_') return 1;
            }
        }
        while (ESP_G2P_READ_U8(p) != ' ') p++;
    }
    return 0;
}
/* The full name of the day or month at w in b; returns its mark in CX_DATES, 0 = none. */
static G2P_NOINLINE int cx_date(const char *w, char *b) {
    const char *p = CX_DATES;
    char c;
    int mark = 0, n = 0, i, same;
    while (is_alpha(w[n])) n++;
    if (n < 3 || !is_upper(*w)) return 0;
    do {
        for (i = 0, same = 1; (c = (char)ESP_G2P_READ_U8(p++)) >= 'A'; ) {
            if (c < 'a') { mark = c; continue; }
            if (i < n && to_lower(w[i]) != c) same = 0;
            b[i++] = c;
        }
        b[i] = 0;
        if (same && n <= i) return mark;
    } while (c != '.');
    return 0;
}
static G2P_NOINLINE void cx_count(g2p_out_t *o, long v) {              /* 0 .. 999,999,999 */
    if (v >= 1000000) { cx_count(o, v / 1000000); emit_word(o, "million"); v %= 1000000; if (!v) return; }
    if (v >= 10000) { cx_count(o, v / 1000); emit_word(o, "thousand"); v %= 1000; if (!v) return; }
    emit_number_0_9999(o, (int)v, 0);
}
static G2P_NOINLINE int cx_inside(const char *p) {
    while (*p == '.' || *p == ' ') p++;
    return is_digit(*p) || *p == ',' || (is_alpha(*p) && !is_upper(*p));
}
static G2P_NOINLINE int cx_next(const char *p) {
    while (*p == '.' || *p == ' ') p++;
    return !*p ? 2 : !is_upper(*p) ? 0 : cx_find(CX_WORDS, p, 0) ? 2 : 1;
}
static G2P_NOINLINE const char *cx_back(const char *text, const char *p) {
    const char *e;
    while (p > text && p[-1] == ' ') p--;
    for (e = p; p > text && cx_wordch(p[-1]); ) p--;
    return p == e ? "" : p;
}
static G2P_NOINLINE int cx_in(const char *s, char c) {
    if (!c) return 0;
    for (; *s; s++) if (*s == c) return 1;
    return 0;
}
static G2P_NOINLINE int cx_dash(const char *p) {
    return *p == '-' ? 1 : (uint8_t)p[0] == 0xE2 && (uint8_t)p[1] == 0x80 && (uint8_t)p[2] == 0x93 ? 3 : 0;
}
static G2P_NOINLINE int cx_digits(const char *p) { int n = 0; while (is_digit(p[n])) n++; return n; }
static G2P_NOINLINE int cx_is_hex(char c) { char l = to_lower(c); return is_digit(c) || (l >= 'a' && l <= 'f'); }
static G2P_NOINLINE int cx_list(const char *list, const char *s, const char *e) {
    if (s >= e || cx_wordch(*e)) return 0;
    for (const char *t = s; t < e; t++) if (!is_alpha(*t) && !is_digit(*t)) return 0;
    return cx_find(list, s, 0);
}

static G2P_NOINLINE void cx_emit_phrase(g2p_out_t *o, const char *p) {
    char b[16]; int i = 0;
    for (;; p++) {
        char c = (char)ESP_G2P_READ_U8(p);
        if (c >= 'a' && c <= 'z') { if (i < 15) b[i++] = c; }
        else { if (i) { b[i] = 0; emit_word(o, b); i = 0; } if (!c) return; }
    }
}

static G2P_NOINLINE void cx_emit_frac(g2p_out_t *o, int num, int den, int emit_num, int glued) {
    if (emit_num) {
        if (glued) emit_word(o, "and");
        if (glued && num == 1 && (den == 2 || den == 4)) emit_word(o, "a");
        else emit_number_0_99(o, num, 0);
    }
    if (den == 2 || den == 4) emit_word(o, den == 2 ? (num == 1 ? "half" : "halves") : (num == 1 ? "quarter" : "quarters"));
    else { emit_number_0_99(o, den, 1); if (num != 1) o->len = append_plural_s(o->buf, o->len, o->cap); }
}

/* Network addresses: IPv4 (optional :port or /prefix) and unified MAC / IPv6 (optional /prefix). */
static G2P_NOINLINE int cx_net(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *q = p;
    int max_pre = 0, d;
    if (p > text && (cx_wordch(p[-1]) || p[-1] == '.' || p[-1] == ':')) return 0;
    /* 1. IPv4 */
    if (is_digit(*p)) {
        int g = 0;
        while (g < 4 && (!g || *q++ == '.') && (d = cx_digits(q)) > 0 && d <= 3 && parse_uint(q, d) <= 255) { q += d; g++; }
        if (g == 4 && !(*q == '.' && is_digit(q[1])) && !is_alpha(*q) && !cx_find("Aversion build release.", cx_back(text, p), 0)) {
            for (const char *r = p; r < q; r++)
                if (*r == '.') emit_word(o, "dot"); else emit_digits_individually(o, r, 1);
            if (*q == ':' && (d = cx_digits(q + 1)) > 0 && d <= 5 && parse_uint(q + 1, d) <= 65535 && q[1 + d] != ':' && !is_alpha(q[1 + d])) {
                emit_word(o, "colon"); emit_digits_individually(o, q + 1, d); q += 1 + d;
            }
            max_pre = 32;
        }
    }
    /* 2. MAC (6 hex pairs, ':' or '-') and IPv6 ('::' + <=7 groups, or 8 colon groups) */
    if (!max_pre && (cx_is_hex(*p) || (p[0] == ':' && p[1] == ':'))) {
        char sep = 0;
        int grp = 0, dbl = 0, mac = 1, ns = 0;
        for (q = p; *q; ) {
            if (q[0] == ':' && q[1] == ':') {
                if (dbl || sep == '-') { grp = 9; break; }
                dbl = 1; sep = ':'; q += 2; ns = 0;
                if (!cx_is_hex(*q)) break;
                continue;
            }
            if (ns) {
                if (!sep && (*q == ':' || *q == '-')) sep = *q;
                if (*q != sep) break;
                if (!cx_is_hex(*++q)) { grp = 9; break; }
            }
            int h = 0; while (cx_is_hex(q[h]) && h < 5) h++;
            if (!h || h > 4) { grp = 9; break; }
            if (h != 2) mac = 0;
            grp++; q += h; ns = 1;
            if (*q != ':' && !(sep != ':' && *q == '-')) break;
        }
        int is_v6 = sep == ':' && (dbl ? grp <= 7 && (grp || q == p + 2) : grp == 8);
        if ((is_v6 || (!dbl && grp == 6 && mac && *q != sep)) && !cx_wordch(*q)) {
            for (const char *r = p; r < q; ) {
                if (r[0] == ':' && r[1] == ':') {
                    if (r > p) out_punct(o, ESP_PH_COMMA);
                    cx_emit_phrase(o, "colon colon"); r += 2;
                    if (r > p + 2 && r < q) out_punct(o, ESP_PH_COMMA);
                } else if (*r == sep) { out_punct(o, ESP_PH_COMMA); r++; }
                else { if (is_digit(*r)) emit_digits_individually(o, r, 1); else emit_acronym(o, r, 1); r++; }
            }
            max_pre = is_v6 ? 128 : 1;
        }
    }
    if (!max_pre) return 0;
    if (max_pre > 1 && *q == '/' && (d = cx_digits(q + 1)) > 0 && d <= 3 && parse_uint(q + 1, d) <= max_pre && q[1 + d] != '/' && !is_alpha(q[1 + d])) {
        emit_word(o, "slash"); emit_number_0_9999(o, parse_uint(q + 1, d), 0); q += 1 + d;
    }
    *pp = q; return 1;
}

/* Unambiguous dates: ISO (YYYY-MM-DD, YYYY/MM/DD) and slashed dates with day > 12. */
static G2P_NOINLINE int cx_date_num(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *q = p;
    if (!is_digit(*p) || (p > text && (cx_wordch(p[-1]) || cx_in("/._-", p[-1])))) return 0;
    int d[3], v[3], cnt = 0; char sep = 0;
    for (; cnt < 3; cnt++) {
        d[cnt] = cx_digits(q);
        if (!d[cnt] || d[cnt] > 4) return 0;
        v[cnt] = parse_uint(q, d[cnt]); q += d[cnt];
        if (!cnt) { if (*q != '-' && *q != '/') return 0; sep = *q; }
        if (*q != sep) { cnt++; break; }
        if (cnt < 2) q++;
    }
    if (cnt < 2 || *q == sep || cx_wordch(*q) || (*q == '.' && is_alpha(q[1]))) return 0;
    int m = 0, day = 0, yr = 0;
    if (cnt == 3 && d[0] == 4 && d[1] == 2 && d[2] == 2 && (unsigned)(v[0] - 1000) < 2000u) { yr = v[0]; m = v[1]; day = v[2]; }
    else if (sep == '/' && cnt == 3 && d[0] <= 2 && d[1] <= 2 && d[2] == 4 && (unsigned)(v[2] - 1800) < 400u) {
        if (v[0] > 12) { day = v[0]; m = v[1]; yr = v[2]; } else if (v[1] > 12) { m = v[0]; day = v[1]; yr = v[2]; }
    } else if (sep == '/' && cnt == 2 && d[0] == 2 && d[1] == 2) {
        int dp = cx_find(CX_DPREP, cx_back(text, p), 0);
        dp = dp && dp != 'B';
        if (v[0] > 12 && (p[3] == '0' || dp)) { day = v[0]; m = v[1]; }
        else if (v[1] > 12 && (p[0] == '0' || dp)) { m = v[0]; day = v[1]; }
    }
    if (m < 1 || m > 12 || day < 1 || day > (m == 2 ? 29 : 30 + ((0xAD5 >> (m - 1)) & 1))) return 0;
    if (m == 5) emit_word(o, "may");
    else {
        const char *mp = CX_DATES; char b[12]; int k = m > 5 ? m - 2 : m - 1, i;
        while ((char)ESP_G2P_READ_U8(mp++) != 'M') {}
        for (; ; k--) {
            char c; for (i = 0; (c = (char)ESP_G2P_READ_U8(mp++)) >= 'a'; ) if (i < 11) b[i++] = c;
            b[i] = 0; if (!k) { emit_word(o, b); break; }
        }
    }
    emit_number_0_99(o, day, 1);
    if (yr) emit_year(o, yr);
    *pp = q; return 1;
}

/* Detect and speak web addresses, mail addresses, filenames and paths. */
static G2P_NOINLINE int cx_addr(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *end = p;
    if (p > text && !is_space_ch(p[-1]) && !cx_in("([\"'<", p[-1])) return 0;
    while (*end && (cx_wordch(*end) || cx_in("./\\-_@:+~?=&%#", *end))) end++;
    while (end > p && cx_in(".:?=&", end[-1])) end--;
    if (end - p < 3) return 0;

    const char *at = 0, *ldot = 0, *lslash = 0, *hend = end, *hdot = 0;
    int ats = 0, slashes = 0;
    for (const char *q = p; q < end; q++) {
        char c = *q;
        if (hend == end && cx_in("/?:#", c)) hend = q;
        if (c == '@') { at = q; ats++; }
        else if (c == '.') { ldot = q; if (q < hend) hdot = q; }
        else if (c == '/') { lslash = q; slashes++; }
    }

    int ok = (hend + 3 < end && hend[0] == ':' && hend[1] == '/' && hend[2] == '/' && cx_list("Ahttp https ftp ws wss.", p, hend))
          || (ats == 1 && at > p && ldot > at + 1 && cx_list(CX_TLDS, ldot + 1, end))
          || (p[0] == '/' && (cx_wordch(p[1]) || p[1] == '.') && (p == text || p[-1] != '<') && *end != '>')
          || ((p[0] == '~' || p[0] == '.') && (p[1] == '/' || (p[0] == '.' && p[1] == '.' && p[2] == '/' && end - p >= 4)))
          || (slashes >= 2 && is_alpha(*p))
          || (hdot && hdot > p + 1 && hdot[-1] != '.' && is_alpha(*p) && !is_upper(hdot[1]) && cx_list(CX_TLDS, hdot + 1, hend))
          || (ldot && ldot > p + 1 && (!lslash || ldot > lslash + 2) &&
              !(is_upper(ldot[1]) && !is_upper(ldot[2])) && cx_list(CX_EXTS, ldot + 1, end));
    if (!ok) return 0;

    for (const char *q = p; q < end; ) {
        if (is_alpha(*q)) {
            char w[32]; int wl = 0;
            while (q < end && is_alpha(*q)) { if (wl < 30) w[wl++] = to_lower(*q); q++; }
            w[wl] = 0;
            if (wl == 1 || cx_find(CX_ADDR_SPELL, w, 0)) emit_acronym(o, w, wl); else emit_word(o, w);
        } else if (is_digit(*q)) {
            int dl = cx_digits(q), val = dl <= 4 ? parse_uint(q, dl) : 0;
            if ((dl > 1 && q[0] == '0') || dl > 4) emit_digits_individually(o, q, dl);
            else if (dl == 4 && (unsigned)(val - 1900) < 200u) emit_year(o, val);
            else emit_number_0_9999(o, val, 0);
            q += dl;
        } else cx_say(o, CX_ADDR_SYM, q++, 1, 0);
    }
    *pp = end; return 1;
}

/* Math/comparison operators and Unicode vulgar fractions. */
static G2P_NOINLINE int cx_ops(g2p_out_t *o, const char *text, const char **pp) {
    static const uint8_t UOP[7][3] ESP_G2P_PROGMEM = {
        {0xC2,0xB1,0}, {0xC3,0x97,0}, {0xC3,0xB7,0},
        {0xE2,0x88,0x92}, {0xE2,0x89,0xA0}, {0xE2,0x89,0xA4}, {0xE2,0x89,0xA5}
    };
    static const char OPS[] ESP_G2P_PROGMEM =
        "plus or minus\0times\0divided by\0minus\0not equal to\0less than\0greater than";
    const char *p = *pp;
    uint8_t b0 = (uint8_t)p[0], b1 = (uint8_t)p[1];
    int op = -1, adv = 0, oreq = 0;
    if (*p == '=') { emit_word(o, "equals"); *pp = p + 1 + (p[1] == '='); return 1; }
    for (int k = 0; k < 7; k++) {
        uint8_t u2 = ESP_G2P_READ_U8(&UOP[k][2]);
        if (b0 == ESP_G2P_READ_U8(&UOP[k][0]) && b1 == ESP_G2P_READ_U8(&UOP[k][1]) && (!u2 || (uint8_t)p[2] == u2)) {
            op = k; adv = u2 ? 3 : 2; oreq = k >= 5; break;
        }
    }
    if (op < 0) {
        if (*p == '>' && p[1] == '=' && (p == text || !cx_in("<=", p[-1]))) { op = 6; oreq = 1; adv = 2; }
        else if (*p == '<' && p[1] == '=' && p[2] != '>') { op = 5; oreq = 1; adv = 2; }
        else if (*p == '!' && p[1] == '=' && p > text && (is_space_ch(p[-1]) || cx_wordch(p[-1]))) { op = 4; adv = 2; }
        else if (*p == '<' || *p == '>') {
            const char *l = p, *r = p + 1;
            int lt = (*p == '<');
            if (cx_in("-=", lt ? p[1] : p > text ? p[-1] : 0)) return 0;
            if (lt) { while (cx_wordch(*r) || cx_in("/_-", *r)) r++; if (r > p + 1 && *r == '>') return 0; r = p + 1; }
            else { const char *t = p; while (t > text && (cx_wordch(t[-1]) || cx_in("/_-", t[-1]))) t--; if (t > text && t[-1] == '<' && t < p) return 0; }
            while (l > text && is_space_ch(l[-1])) l--;
            while (is_space_ch(*r)) r++;
            if (is_digit(*r) || (cx_in("-+$", *r) && is_digit(r[1])) ||
                (l > text && (cx_wordch(l[-1]) || cx_in(")%", l[-1])) && is_alpha(*r))) {
                op = 5 + !lt; adv = 1;
            }
        } else if (*p == '-' && p > text + 1 && p[-1] == ' ' && p[1] == ' ' && is_digit(p[-2]) && is_digit(p[2])) {
            for (const char *s = p + 2; *s && !cx_in(".?!", *s); s++) if (*s == '=') { op = 3; adv = 1; break; }
        }
    }
    if (op >= 0) {
        const char *s = OPS;
        while (op--) { while (ESP_G2P_READ_U8(s++)) {} }
        cx_emit_phrase(o, s);
        if (oreq) cx_emit_phrase(o, "or equal to");
        *pp = p + adv; return 1;
    }
    int fi = (b0 == 0xC2u && (unsigned)(b1 - 0xBCu) < 3u) ? (int)(b1 - 0xBCu)
           : (b0 == 0xE2u && b1 == 0x85u && (unsigned)((uint8_t)p[2] - 0x93u) < 12u) ? (3 + (int)((uint8_t)p[2] - 0x93u)) : -1;
    if (fi >= 0) {
        static const uint8_t FR[15] ESP_G2P_PROGMEM = {
            0x14,0x12,0x34,0x13,0x23,0x15,0x25,0x35,0x45,0x16,0x56,0x18,0x38,0x58,0x78
        };
        uint8_t f = ESP_G2P_READ_U8(&FR[fi]);
        cx_emit_frac(o, f >> 4, f & 15, 1, p > text && is_digit(p[-1]));
        *pp = p + (fi < 3 ? 2 : 3); return 1;
    }
    return 0;
}

/* Ratios (16:9, 1:25,000, 1:2:3, aspect ratio 16:10), leaving clock times H:MM and H:MM:SS alone. */
static G2P_NOINLINE int cx_ratio(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *q = p;
    if (!is_digit(*p) || (p > text && (is_alpha(p[-1]) || p[-1] == ':' || p[-1] == '.'))) return 0;
    long v[3]; int cnt = 0, z2 = 0, clk = 1;
    for (; cnt < 3; cnt++) {
        if (cnt == 1) z2 = (*q == '0');
        int d = cx_digits(q), tot = d, hc = 0;
        if (!d || d > 9) return 0;
        long val = parse_uint(q, d); q += d;
        while (d <= 3 && tot <= 6 && *q == ',' && cx_digits(q + 1) == 3) { val = val * 1000 + parse_uint(q + 1, 3); q += 4; tot += 3; hc = 1; }
        if (hc || d > 2 || (cnt && d != 2) || val > (cnt ? 59 : 23)) clk = 0;
        v[cnt] = val;
        if (*q != ':' || !is_digit(q[1])) { cnt++; break; }
        if (cnt < 2) q++;
    }
    if (cnt < 2 || *q == ':' || (cx_is_hex(*q) && !is_digit(*q))) return 0;
    if (clk) {
        char q0 = to_lower(q[0]);
        if (cnt == 3 || z2 || ((q0 == 'a' || q0 == 'p') && to_lower(q[1 + (q[1] == '.')]) == 'm') ||
            cx_find(CX_DPREP, cx_back(text, p), 0) >= 'B') return 0;
        static const char RCUE[] ESP_G2P_PROGMEM = "Aratio scale odds aspect mix dilut contrast gear zoom split.";
        int cue = 0; const char *w = p;
        for (int k = 0; k < 4 && !cue && *(w = cx_back(text, w)); k++) cue = cx_find(RCUE, w, 1) != 0;
        if (!cue) { w = q; while (*w == ' ') w++; cue = cx_find(RCUE, w, 1) != 0; }
        if (!cue) return 0;
    }
    for (int k = 0; k < cnt; k++) { if (k) emit_word(o, "to"); cx_count(o, v[k]); }
    *pp = q; return 1;
}

/* Phone and part numbers, digit by digit with a short pause between the groups. */
static G2P_NOINLINE int cx_phone(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *q = p, *r;
    int plus = *p == '+', sig = 0, n = 0, tot = 0, hy = 0, big = 0, yr = 0, ok = 0, i, d;
    if (p > text && (cx_wordch(p[-1]) || p[-1] == '-' || p[-1] == '.')) return 0;
    if (plus) q++;
    do {
        r = q;
        while (*q == ' ' || *q == '-' || *q == '(' || *q == ')' || (*q == '.' && is_digit(q[1]))) q++;
        d = cx_digits(q);
        if (!d || (n && q == r) || q - r > 3 || d > 15 || ((q[d] == ':' || q[d] == '/' || q[d] == ',') && is_digit(q[d + 1]))) break;
        if (n) { if (r[0] == '-' && q == r + 1) hy++; else if (hy > 1 && !plus) break; }
        sig = (sig & 0xFFF) << 4 | d; tot += d; n++; big += d > 2; yr |= d == 4;
        r = q += d;
        if ((sig & 0xFFF) == 0x334 && (*q != '-' || !is_digit(q[1]))) ok = n == 3 || plus || (n == 4 && sig == 0x1334);
        if (sig == 0x34 && hy && *p > '1' && *q != '-' && (q[-1] != '0' || q[-2] != '0')) ok = 1;
    } while (!ok && tot < 13);
    if (!ok) {
        q = r;
        ok = n == 1 ? tot > 9 : plus ? tot > 7 : *p == '0' ? is_digit(p[2]) && tot > 8
           : big && hy > 1 && hy == n - 1 && (n > 3 || big > 1 || !yr);
        if (!ok) return 0;
    }
    if (plus) emit_word(o, "plus");
    for (r = p; r < q; r++) {
        if (!is_digit(*r)) continue;
        d = cx_digits(r);
        for (i = d; i--; r++) {
            emit_digits_individually(o, r, 1);
            if (i ? d > 6 && (i == 4 || (d > 8 && (i == 7 || i == 10))) : r + 1 < q) out_punct(o, ESP_PH_COMMA);
        }
        r--;
    }
    *pp = q; return 1;
}

/* World War II, Chapter IV, Henry VIII, Robert Kennedy IV, the XIX century. */
static G2P_NOINLINE int cx_roman(g2p_out_t *o, const char *text, const char *p, int n) {
    static const char R[7][3] ESP_G2P_PROGMEM = { "L", "XL", "X", "IX", "V", "IV", "I" };
    static const uint8_t V[7] ESP_G2P_PROGMEM = { 50, 40, 10, 9, 5, 4, 1 };
    const char *b = cx_back(text, p);
    int v = 0, i = 0, k, r, cent, cue;
    for (k = 0; k < 7; k++) {
        const int len = 1 + (k & 1);
        for (r = k == 2 || k == 6 ? 3 : 1; r-- && i + len <= n && p[i] == (char)ESP_G2P_READ_U8(&R[k][0]) && (len < 2 || p[i + 1] == (char)ESP_G2P_READ_U8(&R[k][1])); i += len)
            v += ESP_G2P_READ_U8(&V[k]);
    }
    if (!v || i < n || !*b) return 0;
    cent = n > 1 && p[n] == ' ' && cx_find("Acentur.", p + n + 1, 1);
    cue = cx_find(CX_ROMAN, b, 0);
    if (cue == 'K' && (!is_upper(*b) || (v == 1 && !cx_find("Aking queen pope emperor tsar czar.", cx_back(text, b), 0)))) cue = 0;
    int cap_b = is_upper(*b) && !is_upper(b[1]) && !cx_find(CX_WORDS, b, 0);
    if (!cue && !cent && v == 4 && cap_b) {
        const char *b2 = cx_back(text, b);
        if (is_upper(*b2) && !is_upper(b2[1]) && !cx_find(CX_WORDS, b2, 0)) cue = 'K';
    }
    if (!cent && (v == 1 ? cue != 'K' && (cue != 'A' || !is_upper(*b)) : !cue && (n < 2 || v == 4 || v == 40 || !cap_b))) return 0;
    if (cue == 'K' && !cent) {
        out_begin_word(o); out_push(o, ESP_PH_DH);
        out_push(o, v == 8 || v == 11 || v == 18 || v / 10 == 8 ? ESP_PH_IH : ESP_PH_SCHWA);
    }
    emit_number_0_99(o, v, cent || cue == 'K');
    return 1;
}

/* Try at *pp; when something was said, move *pp on and return 1. */
static G2P_NOINLINE int cx_norm(g2p_out_t *o, const char *text, const char **pp) {
    const char *p = *pp, *q, *cur = 0, *cpfx = 0;
    int n, i, num;
    char name[12], next[12];
    long v = 0;
    if (*p == '#' && is_digit(p[1])) { emit_word(o, "number"); *pp = p + 1; return 1; }
    if (cx_addr(o, text, pp) || cx_net(o, text, pp) || cx_date_num(o, text, pp) || cx_ops(o, text, pp)) return 1;
    if ((*p == '+' || *p == '(' || is_digit(*p)) && cx_phone(o, text, pp)) return 1;
    if (cx_ratio(o, text, pp)) return 1;

    /* 12,500   10000   $5   $1,299.99   $2.5 million   US$4.2 million   £20   €15   ¥500   ₹250 */
    q = p;
    if (is_upper(p[0]) && is_upper(p[1]) && p[2] == '$' && is_digit(p[3]) && cx_find("Aus ca au nz hk.", p, 0)) {
        cur = "dollars"; cpfx = p; q += 3;
    } else if (*q == '$') { cur = "dollars"; q++; }
    else if ((uint8_t)q[0] == 0xC2u && ((uint8_t)q[1] == 0xA3u || (uint8_t)q[1] == 0xA5u)) { cur = (uint8_t)q[1] == 0xA3u ? "pounds" : "yen"; q += 2; }
    else if ((uint8_t)q[0] == 0xE2u && (uint8_t)q[1] == 0x82u && ((uint8_t)q[2] == 0xACu || (uint8_t)q[2] == 0xB9u)) { cur = (uint8_t)q[2] == 0xACu ? "euros" : "rupees"; q += 3; }
    n = cx_digits(q);
    if (n && n < 10) {
        const char *big = 0, *r;
        const int glued = p > text && (is_alpha(p[-1]) || (p[-1] == '-' && p > text + 1 && is_upper(p[-2])));
        if (!cur && *p == '0' && n > 1 && !((q[n] == ':' || q[n] == '/' || q[n] == '.') && is_digit(q[n + 1])) && !cx_dash(q + n) && (glued || !cx_dash(p - (p > text))) &&
            (n > 2 || glued || cx_find(CX_LABEL, cx_back(text, p), 0))) {
            emit_digits_individually(o, p, n); *pp = p + n; return 1;
        }
        if (!cur && *p == '1' && (n == 3 || n == 4) && q[n] == 's' && !is_alpha(q[n + 1]) && parse_uint(p, n) % 100 == 0 && p[1] == '0') {
            emit_word(o, n == 3 ? "hundreds" : "thousands"); *pp = p + n + 1; return 1;
        }
        for (r = p + n; !cur && is_upper(*r); ) r++;
        if (!cur && (n == 3 || n == 4) && *p != '0' && parse_uint(p, n) % 1000 && (glued || (r > p + n && is_digit(*r)) || (p[n] == 'p' && !is_alpha(p[n + 1])))) {
            emit_year(o, parse_uint(p, n)); *pp = p + n; return 1;
        }
        for (i = 0; i < n; i++) v = v * 10 + (*q++ - '0');
        for (i = n > 3; n < 7 && !i && *q == ',' && cx_digits(q + 1) == 3; q += 4, n += 3) v = v * 1000 + parse_uint(q + 1, 3);
        i = *q == '.' ? cx_digits(q + 1) : 0;
        r = i ? q + 1 + i : q;
        int big_skip = 0;
        if (cur && *r == ' ') {
            num = cx_find("Mmillion Bbillion Ttrillion.", r + 1, 0);
            if (num) { big = num == 'M' ? "million" : num == 'B' ? "billion" : "trillion"; big_skip = num == 'T' ? 9 : 8; }
        } else if (cur && !cx_wordch(r[1])) {
            big = (*r == 'k' || *r == 'K') ? "thousand" : *r == 'M' ? "million" : *r == 'B' ? "billion" : *r == 'T' ? "trillion" : 0;
            if (big) r++;
        }
        if (cur && *q == 's' && !is_alpha(q[1])) {
            cx_count(o, v); o->len = append_plural_s(o->buf, o->len, o->cap); *pp = q + 1; return 1;
        }
        num = q - p > n || (n > 4 && q[-1] == '0' && q[-2] == '0');
        if (cur || num) {
            cx_count(o, v);
            if (r != q && (!cur || big || i != 2) && i) { emit_word(o, "point"); emit_digits_individually(o, q + 1, i); i = 0; }
            if (big) { emit_word(o, big); r += big_skip; }
            if (cur) {
                if (cpfx) {
                    if (*cpfx == 'U') emit_acronym(o, "US", 2);
                    else cx_say(o, "CA=canadian AU=australian NZ=new_zealand HK=hong_kong ", cpfx, 2, 0);
                }
                char one[10];
                read_progmem_str(cur, one, (*cur != 'y' && v == 1 && !big) ? strlen(cur) : sizeof(one));
                emit_word(o, one);
                if (r != q && i == 2 && !big && (num = parse_uint(q + 1, 2)) > 0) {
                    emit_word(o, "and"); emit_number_0_99(o, num, 0);
                    emit_word(o, *cur == 'p' ? (num == 1 ? "penny" : "pence") : (num == 1 ? "cent" : "cents"));
                }
            }
            *pp = r; return 1;
        }
        return 0;
    }

    for (q = p; q > text && q[-1] == ' '; ) q--;
    num = q > text && is_digit(q[-1]);
    for (n = 0; is_alpha(p[n]); ) n++;
    if (n && (word_letter(p + n) || combining_mark(p + n))) return 0;
    if (num) {
        const char *s = q;
        while (s > text && is_digit(s[-1])) s--;
        i = (int)(q - s);
        int sing = (i == 1 && *s == '1');
        if ((uint8_t)p[0] == 0xC2u && (uint8_t)p[1] == 0xA2u) { emit_word(o, sing ? "cent" : "cents"); *pp = p + 2; return 1; }
        if (((uint8_t)p[0] == 0xCEu && (uint8_t)p[1] == 0xA9u) || ((uint8_t)p[0] == 0xE2u && (uint8_t)p[1] == 0x84u && (uint8_t)p[2] == 0xA6u)) {
            emit_word(o, sing ? "ohm" : "ohms"); *pp = p + ((uint8_t)p[0] == 0xCEu ? 2 : 3); return 1;
        }
        if ((num = cx_dash(p)) != 0 && s[-(s > text)] != '-' && (uint8_t)s[-(s > text)] != 0x93 && !is_alpha(s[-(s > text)])) {
            int b = cx_digits(p + num);
            if (b && (b == i || (i <= 3 && b <= 3) || (i == 3 && b == 4)) && b < 5 && p[num + b] != '-' && !is_alpha(p[num + b])) { emit_word(o, "to"); *pp = p + num; return 1; }
        }
        num = 1;
        if (*p == '/' && i == 1 && *s >= '1' && *s <= '9' && (s == text || s[-1] != '/') && is_digit(p[1]) && p[1] != '0') {
            int dl = cx_digits(p + 1);
            if (dl <= 2 && p[1 + dl] != '/' && !is_alpha(p[1 + dl])) {
                int fn = *s - '0', fd = parse_uint(p + 1, dl);
                if ((fd >= 2 && fd <= 4) || ((fd == 5 || fd == 6 || fd == 8 || fd == 10 || fd == 16) && fn < fd &&
                    cx_find(CX_DPREP, cx_back(text, s), 0) != 'A' && cx_find(CX_DPREP, cx_back(text, s), 0) != 'C')) {
                    cx_emit_frac(o, fn, fd, 0, 0); *pp = p + 1 + dl; return 1;
                }
            }
        }
        if (p == q && *p == 's' && n == 1) {
            const char *w = p + 1 + (p[1] == ' ');
            cur = "Afor wait every after within in hold about to Btimer left remaining countdown then.";
            v = cx_find(cur, w, 0) == 'B' || (cx_find(cur, cx_back(text, s), 0) && (!is_alpha(*w) || cx_find(CX_WORDS, w, 0)));
            if (i > 3) v = 0;
            if (s > text && s[-1] == '.') v = 1;
            if (!v && (i > 1 ? q[-1] == '0' || i > 2 : !is_upper(cx_back(text, s)[0]) && !is_upper(cx_back(text, s)[*cx_back(text, s) != 0]))) {
                o->len = append_plural_s(o->buf, o->len, o->cap); *pp = p + 1; return 1;
            }
            num = v || i > 1;
        }
        if (n <= 2 && (*p == 'a' || *p == 'p')) {
            const char *e = p + 1;
            if (*e == '.') e++;
            if (*e == 'm' && !is_alpha(e[1])) {
                emit_acronym(o, *p == 'a' ? "AM" : "PM", 2);
                e++; if (*e == '.' && e[-2] == '.' && (cx_inside(e) || cx_date(e + (e[1] ? 2 : 0), name))) e++;
                *pp = e; return 1;
            }
        }
        if (n && num) {
            int plural = (!sing || (s > text && !is_space_ch(s[-1]))) && !cx_find("Aa an.", cx_back(text, s), 0);
            int sup = (n <= 2 && (uint8_t)p[n] == 0xC2u && ((uint8_t)p[n + 1] == 0xB2u || (uint8_t)p[n + 1] == 0xB3u)) ? ((uint8_t)p[n + 1] - 0xB0u) : 0;
            if (n == 2 && p[0] == 'f' && p[1] == 't' && !plural && !sup) { emit_word(o, "foot"); *pp = p + 2; return 1; }
            if (sup) emit_word(o, sup == 2 ? "square" : "cubic");
            if (cx_say(o, CX_UNITS, p, n, plural)) {
                p += n + (sup ? 2 : 0);
                if (p[0] == '/' && (p[1] == 'h' || p[1] == 's') && !is_alpha(p[2])) { cx_emit_phrase(o, p[1] == 'h' ? "per hour" : "per second"); p += 2; }
                else if (*p == '.' && cx_inside(p)) p++;
                *pp = p; return 1;
            }
        }
    }
    if (num && *p == 'x' && (is_digit(p[1]) || (p[1] == ' ' && is_digit(p[2])))) { emit_word(o, "by"); *pp = p + 1; return 1; }
    if (!n || (p > text && p[-1] == '\'')) return 0;
    q = p + n;
    if (cx_roman(o, text, p, n)) {
        i = *q == '\'' ? 1 : (uint8_t)q[0] == 0xE2 && (uint8_t)q[1] == 0x80 && (uint8_t)q[2] == 0x99 ? 3 : 0;
        if (i && q[i] == 's' && !is_alpha(q[i + 1])) { o->len = append_plural_s(o->buf, o->len, o->cap); q += i + 1; }
        *pp = q; return 1;
    }
    if (n == 2 && (*q == '.' || *p == 'S') && to_lower(*p) == 's' && p[1] == 't') {
        const char *r = cx_back(text, p);
        i = cx_next(q + (*q == '-'));
        if (i == 1 && q[1] && !is_alpha(q[1 + (*q == '.' && q[1] == ' ') + 1])) i = 0;
        if (i == 1 && (!is_digit(*r) || is_alpha(r[cx_digits(r)]))) while (is_upper(*r)) r = cx_back(text, r);
        else r = "";
        emit_word(o, i == 1 && !is_digit(*r) ? "saint" : "street");
        *pp = q + (*q == '.' && i != 2); return 1;
    }
    if (n < 6 && (v = cx_date(p, name)) != 0 && (v != 'M' || num || (cx_inside(q) && (*q == '.' || (*q == ' ' && is_digit(q[1])))))) {
        const char *e = q;
        i = cx_find(CX_WORDS, cx_back(text, p), 0);
        while (*e && (*e < '0' || cx_dash(e)) && (uint8_t)*e != 0xC2) e += cx_dash(e) ? cx_dash(e) : 1;
        if (v != 'A' || (i != K_THE && (is_digit(*e) || cx_date(e, next) || (*q == '.' && cx_inside(q)) || i == K_IN || i == K_AND || i == K_TO))) {
            for (;;) {
                emit_word(o, name);
                if (*q == '.' && cx_next(q) != 2) q++;
                for (e = q; *e == ' '; ) e++;
                if ((i = cx_dash(e)) == 0) break;
                for (e += i; *e == ' '; ) e++;
                if (!cx_date(e, name)) break;
                emit_word(o, "to");
                for (q = e; is_alpha(*q); ) q++;
            }
            *pp = q; return 1;
        }
    }
    if (n <= 3 && ((i = cx_find("Ano Bext.", p, 0)) == 'A' ? (*q == '.' && q[1] != '.') : (i == 'B' && ((*q == '.' && q[1] != '.') || *q == ' ')))) {
        const char *d = q + (*q == '.');
        while (*d == ' ') d++;
        if (is_digit(*d)) { emit_word(o, i == 'A' ? "number" : "extension"); *pp = q + (*q == '.'); return 1; }
    }
    if (n == 1 && (*q != '\'' || !word_letter(q + 1))) {
        char b[8];
        int lab, say = is_upper(*p);
        lab = cx_find(CX_LABEL, cx_back(text, p), 0);
        for (b[0] = *p, i = 1; i < 7 && *q == '.'; q = cur + 1) {
            cur = q + 1;
            if (*cur == ' ' && is_upper(cur[1]) && cur[2] == '.' && !lab) cur++;
            if (!is_alpha(*cur) || is_alpha(cur[1])) break;
            b[i++] = *cur;
        }
        if (*p == 'I') say = *q == '.' && cx_next(q) == 1;
        if (*p == 'A') {
            const char *r = cx_back(text, p);
            const int k = *r && r > text && (uint8_t)r[-1] == 0x99 ? 0 : cx_find(CX_WORDS, r, 0);
            say = lab || k == K_THE || (p > text && p[-1] == '-' && *q == '-' && !is_digit(q[1]) ? 0 : (is_upper(*r) && !k && *q && (is_digit(q[1]) || (is_alpha(q[1]) && !is_upper(q[1])))) || (*q != ' ' && (uint8_t)*q < 128) || (cx_find("Ato and or.", q + 1, 0) && q[3] != '-'));
        }
        if (to_lower(*p) != 'i' && (is_digit(*q) || (p > text && is_digit(p[-1])))) say = 1;
        if (i > 1 || say) {
            emit_acronym(o, b, i);
            *pp = q + (*q == '.' && (cx_inside(q) || is_alpha(q[1]) || ((!lab || i > 1) && cx_next(q) == 1))); return 1;
        }
    }
    if ((n == 2 || (n == 3 && !(is_vowel_ch(p[1]) && !is_vowel_ch(*p) && !is_vowel_ch(p[2])))) && is_upper(*p) && is_upper(p[1]) && is_upper(q[-1]) &&
        (is_digit(q[*q == '-']) || (p > text && is_digit(p[-1])))) {
        emit_acronym(o, p, n); *pp = q; return 1;
    }
    return 0;
}
