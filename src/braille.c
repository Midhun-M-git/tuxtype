/*
   braille.c:

   Description: Functions for loading the Braille map (UTF-8 safe) and
                normalising key-chord order before dictionary lookup.

   Copyright 2013, 2026.
   Author: Nalin.x.Linux < Nalin.x.Linux@gmail.com >
*/

#include "globals.h"
#include "funcs.h"
#include "SDL_extras.h"
#include "braille.h"
#include "typing_input.h"
#include <ctype.h>
#include <string.h>
#include <wctype.h>

void arrange_in_order(wchar_t *disorder)
{
    static const wchar_t order[] = L"fdsjkl";
    wchar_t temp[BRAILLE_MAP_MAX];
    int iter = 0, i, j, len;

    if (!disorder)
        return;

    wcsncpy(temp, disorder, BRAILLE_MAP_MAX - 1);
    temp[BRAILLE_MAP_MAX - 1] = L'\0';

    len = (int)wcslen(temp);
    disorder[0] = L'\0';

    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < len; j++)
        {
            if (order[i] == temp[j] && iter < BRAILLE_MAP_MAX - 1)
            {
                disorder[iter++] = order[i];
                break; /* deduplicate identical dot key */
            }
        }
    }
    disorder[iter] = L'\0';
}

static size_t split_utf8_tokens(char *line, char *tokens[4])
{
    size_t count = 0;
    char *p = line;

    while (*p != '\0' && count < 4)
    {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        if (*p == '\0')
            break;
        tokens[count++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
            p++;
        if (*p != '\0')
            *p++ = '\0';
    }
    return count;
}

int braille_language_loader(const char *language)
{
    int iter = 0;
    FILE *fp = NULL;
    char file[FNLEN * 2 + 16];
    char raw_line[512];

    if (!language || language[0] == '\0')
        return 0;

    snprintf(file, sizeof(file), "%s/braille/%s",
             settings.default_data_path, language);
    fp = fopen(file, "rb");
    if (fp == NULL)
    {
        DEBUGCODE { fprintf(stderr, "braille_language_loader: couldn't open '%s'\n", file); }
        return 0;
    }

    /* Always clear previous language / numerical entries before loading */
    memset(braille_key_value_map, 0, sizeof(braille_key_value_map));

    while (iter < BRAILLE_MAP_MAX && fgets(raw_line, sizeof(raw_line), fp) != NULL)
    {
        char *p = raw_line;
        /* Strip UTF-8 BOM if present on line 1 */
        if ((unsigned char)p[0] == 0xEF &&
            (unsigned char)p[1] == 0xBB &&
            (unsigned char)p[2] == 0xBF)
        {
            p += 3;
        }

        char *tokens[4] = {NULL, NULL, NULL, NULL};
        size_t fields = split_utf8_tokens(p, tokens);

        if (fields == 4)
        {
            TuxInput_DecodeUTF8(tokens[0], braille_key_value_map[iter].key, 100);
            TuxInput_DecodeUTF8(tokens[1], braille_key_value_map[iter].value_begin, 100);
            TuxInput_DecodeUTF8(tokens[2], braille_key_value_map[iter].value_middle, 100);
            TuxInput_DecodeUTF8(tokens[3], braille_key_value_map[iter].value_end, 100);
            if (braille_key_value_map[iter].key[0] != L'\0')
                iter++;
        }
        else if (fields == 2)
        {
            TuxInput_DecodeUTF8(tokens[0], braille_key_value_map[iter].key, 100);
            TuxInput_DecodeUTF8(tokens[1], braille_key_value_map[iter].value_begin, 100);
            wcscpy(braille_key_value_map[iter].value_middle, braille_key_value_map[iter].value_begin);
            wcscpy(braille_key_value_map[iter].value_end,    braille_key_value_map[iter].value_begin);
            if (braille_key_value_map[iter].key[0] != L'\0')
                iter++;
        }
    }

    fclose(fp);
    return (iter > 0) ? 1 : 0;
}

int braille_load_theme_map(const char *theme_name, int use_english)
{
    char file_name[128];

    if (use_english || !theme_name || theme_name[0] == '\0')
        return braille_language_loader("english.txt");

    snprintf(file_name, sizeof(file_name), "%s.txt", theme_name);
    if (braille_language_loader(file_name))
        return 1;

    /* Script-shared and Latin-language fallbacks */
    if (strcmp(theme_name, "marathi") == 0 || strcmp(theme_name, "nepali") == 0)
        return braille_language_loader("hindi.txt");

    if (strcmp(theme_name, "spanish") == 0 || strcmp(theme_name, "asturian") == 0)
        return braille_language_loader("espanol.txt");

    /* Any remaining theme whose keyboard uses Latin script falls back to English Braille */
    if (strcmp(theme_name, "russian") != 0 &&
        strcmp(theme_name, "armenian") != 0 &&
        strcmp(theme_name, "ukrainian") != 0 &&
        strcmp(theme_name, "belarussian") != 0 &&
        strcmp(theme_name, "bulgarian") != 0 &&
        strcmp(theme_name, "greek") != 0 &&
        strcmp(theme_name, "hebrew") != 0 &&
        strcmp(theme_name, "korean") != 0 &&
        strcmp(theme_name, "thai") != 0)
    {
        return braille_language_loader("english.txt");
    }

    return 0;
}

int braille_find_entry(wchar_t target_ch, int use_english, int *out_pos)
{
    int i;
    int pass;
    wchar_t folded;

    (void)use_english;
    if (target_ch == L'\0')
        return -1;

    folded = TuxInput_FoldCase(target_ch);

    for (pass = 0; pass < 2; pass++)
    {
        for (i = 0; i < BRAILLE_MAP_MAX; i++)
        {
            wchar_t vb = braille_key_value_map[i].value_begin[0];
            wchar_t vm = braille_key_value_map[i].value_middle[0];
            wchar_t ve = braille_key_value_map[i].value_end[0];
            int match_b, match_m, match_e;

            if (braille_key_value_map[i].key[0] == L'\0')
                break;

            if (pass == 0)
            {
                match_b = (vb == target_ch);
                match_m = (vm == target_ch);
                match_e = (ve == target_ch);
            }
            else
            {
                match_b = (vb != L'\0' && TuxInput_FoldCase(vb) == folded);
                match_m = (vm != L'\0' && TuxInput_FoldCase(vm) == folded);
                match_e = (ve != L'\0' && TuxInput_FoldCase(ve) == folded);
            }

            if (match_b || match_m || match_e)
            {
                if (out_pos)
                {
                    if (match_b)
                        *out_pos = 0;
                    else if (match_m)
                        *out_pos = 1;
                    else
                        *out_pos = 2;
                }
                return i;
            }
        }
    }
    return -1;
}

int braille_validate_keys(const char *keys)
{
    int i, j;

    if (!keys)
        return 0;

    if (strlen(keys) != 6)
        return 0;

    for (i = 0; i < 6; i++)
    {
        unsigned char c = (unsigned char)keys[i];
        /* Must be printable non-space ASCII and not uppercase */
        if (c < 0x21 || c > 0x7E)
            return 0;
        if (c >= 'A' && c <= 'Z')
            return 0;
        if (c == 'g' || c == ';')
            return 0;
        for (j = i + 1; j < 6; j++)
        {
            if (keys[i] == keys[j])
                return 0;
        }
    }
    return 1;
}

wchar_t braille_map_input_key(wchar_t key)
{
    static const wchar_t canonical[6] = { L'f', L'd', L's', L'j', L'k', L'l' };
    const char *active = braille_validate_keys(settings.braille_keys)
                         ? settings.braille_keys
                         : DEFAULT_BRAILLE_KEYS;
    wchar_t k = key;
    int i;

    if (k >= L'A' && k <= L'Z')
        k = (wchar_t)(k + (L'a' - L'A'));

    for (i = 0; i < 6; i++)
    {
        if (k == (wchar_t)(unsigned char)active[i])
            return canonical[i];
    }

    /* Preserve special non-dot control keys used in practice mode */
    if (k == L' ' || k == L'g' || k == L';')
        return k;

    return L'\0';
}

static void braille_announce_focus(int focus, const char *draft_keys, const char *status_msg)
{
    if (status_msg && status_msg[0] != '\0')
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);

    if (focus >= 0 && focus < 6)
    {
        char ch = draft_keys[focus];
        char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE,
                    (status_msg && status_msg[0] != '\0') ? APPEND : INTERRUPT,
                    _("Dot %d key: %c"), focus + 1, up);
    }
    else if (focus == 6)
    {
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE,
                    (status_msg && status_msg[0] != '\0') ? APPEND : INTERRUPT,
                    "%s", _("Save"));
    }
    else if (focus == 7)
    {
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE,
                    (status_msg && status_msg[0] != '\0') ? APPEND : INTERRUPT,
                    "%s", _("Reset"));
    }
    else if (focus == 8)
    {
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE,
                    (status_msg && status_msg[0] != '\0') ? APPEND : INTERRUPT,
                    "%s", _("Cancel"));
    }
}

void SetupBrailleKeys(void)
{
    enum {
        FOCUS_SAVE = 6,
        FOCUS_RESET = 7,
        FOCUS_CANCEL = 8,
        FOCUS_COUNT = 9
    };

    char draft[7];
    char status_msg[128];
    int focus = 0;
    int stop = 0;
    int redraw = 1;
    int i;
    SDL_Event ev;
    SDL_Surface *surf_screen = T4K_GetScreen();
    SDL_Rect dot_rects[6];
    SDL_Rect btn_rects[3];
    const char *btn_labels[3];
    SDL_Surface *btn_img = NULL;
    SDL_Surface *title_surf = NULL;
    SDL_Surface *inst_surf = NULL;
    int last_w = -1;
    int last_h = -1;

    if (!surf_screen)
        return;

    TuxInput_Suspend();

    if (braille_validate_keys(settings.braille_keys))
        memcpy(draft, settings.braille_keys, 6);
    else
        memcpy(draft, DEFAULT_BRAILLE_KEYS, 6);
    draft[6] = '\0';
    status_msg[0] = '\0';

    btn_labels[0] = _("Save");
    btn_labels[1] = _("Reset");
    btn_labels[2] = _("Cancel");

    LoadBothBkgds("title/menu_bkg.jpg");
    btn_img = LoadImage("wordlist_button.png", IMG_ALPHA);

    memset(dot_rects, 0, sizeof(dot_rects));
    memset(btn_rects, 0, sizeof(btn_rects));

    T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s.", _("Setup Braille Keys"));
    T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.",
                _("Press a key for dots 1-6. Tab or arrows move, Enter saves, Esc cancels."));
    {
        char ch = draft[0];
        char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, _("Dot %d key: %c"), 1, up);
    }

    while (!stop)
    {
        int have_ev = redraw ? SDL_PollEvent(&ev) : SDL_WaitEventTimeout(&ev, 25);
        while (have_ev)
        {
            if (HandleWindowResizeEvent(&ev))
            {
                surf_screen = T4K_GetScreen();
                redraw = 1;
                have_ev = SDL_PollEvent(&ev);
                continue;
            }
            switch (ev.type)
            {
                case SDL_EVENT_QUIT:
                    stop = 1;
                    break;

                case SDL_EVENT_WINDOW_EXPOSED:
                    T4K_PresentScreen();
                    break;

                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                {
                    int mx = (int)ev.button.x;
                    int my = (int)ev.button.y;
                    int handled = 0;

                    for (i = 0; i < 6; i++)
                    {
                        if (inRect(dot_rects[i], mx, my))
                        {
                            focus = i;
                            status_msg[0] = '\0';
                            braille_announce_focus(focus, draft, NULL);
                            redraw = 1;
                            handled = 1;
                            break;
                        }
                    }
                    if (handled)
                        break;

                    if (inRect(btn_rects[0], mx, my))
                    {
                        if (braille_validate_keys(draft))
                        {
                            memcpy(settings.braille_keys, draft, 6);
                            settings.braille_keys[6] = '\0';
                            SaveSettings();
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Braille keys saved."));
                            stop = 1;
                        }
                        else
                        {
                            snprintf(status_msg, sizeof(status_msg), "%s", _("Invalid Braille keys. Choose 6 unique keys."));
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                            redraw = 1;
                        }
                    }
                    else if (inRect(btn_rects[1], mx, my))
                    {
                        memcpy(draft, DEFAULT_BRAILLE_KEYS, 6);
                        draft[6] = '\0';
                        snprintf(status_msg, sizeof(status_msg), "%s", _("Reset to default keys: F D S J K L."));
                        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                        redraw = 1;
                    }
                    else if (inRect(btn_rects[2], mx, my))
                    {
                        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Cancelled."));
                        stop = 1;
                    }
                    break;
                }

                case SDL_EVENT_KEY_DOWN:
                {
                    SDL_Keycode key = ev.key.key;

                    if (ev.key.repeat)
                        break;

                    if (key == SDLK_F5)
                    {
                        ToggleTTS();
                        break;
                    }
                    if (key == SDLK_F9)
                    {
                        ToggleBraille();
                        break;
                    }
                    if (key == SDLK_F10)
                    {
                        SwitchScreenMode();
                        surf_screen = T4K_GetScreen();
                        redraw = 1;
                        break;
                    }
                    if (key == SDLK_ESCAPE)
                    {
                        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Cancelled."));
                        stop = 1;
                        break;
                    }
                    if (key == SDLK_TAB)
                    {
                        if (ev.key.mod & SDL_KMOD_SHIFT)
                            focus = (focus + FOCUS_COUNT - 1) % FOCUS_COUNT;
                        else
                            focus = (focus + 1) % FOCUS_COUNT;
                        status_msg[0] = '\0';
                        braille_announce_focus(focus, draft, NULL);
                        redraw = 1;
                        break;
                    }
                    if (key == SDLK_UP || key == SDLK_LEFT)
                    {
                        focus = (focus + FOCUS_COUNT - 1) % FOCUS_COUNT;
                        status_msg[0] = '\0';
                        braille_announce_focus(focus, draft, NULL);
                        redraw = 1;
                        break;
                    }
                    if (key == SDLK_DOWN || key == SDLK_RIGHT)
                    {
                        focus = (focus + 1) % FOCUS_COUNT;
                        status_msg[0] = '\0';
                        braille_announce_focus(focus, draft, NULL);
                        redraw = 1;
                        break;
                    }
                    if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
                    {
                        if (focus == FOCUS_SAVE)
                        {
                            if (braille_validate_keys(draft))
                            {
                                strncpy(settings.braille_keys, draft, 6);
                                settings.braille_keys[6] = '\0';
                                SaveSettings();
                                T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Braille keys saved."));
                                stop = 1;
                            }
                            else
                            {
                                snprintf(status_msg, sizeof(status_msg), "%s", _("Invalid Braille keys. Choose 6 unique keys."));
                                T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                                redraw = 1;
                            }
                        }
                        else if (focus == FOCUS_RESET)
                        {
                            memcpy(draft, DEFAULT_BRAILLE_KEYS, 6);
                            draft[6] = '\0';
                            snprintf(status_msg, sizeof(status_msg), "%s", _("Reset to default keys: F D S J K L."));
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                            redraw = 1;
                        }
                        else if (focus == FOCUS_CANCEL)
                        {
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Cancelled."));
                            stop = 1;
                        }
                        else
                        {
                            focus = (focus + 1) % FOCUS_COUNT;
                            status_msg[0] = '\0';
                            braille_announce_focus(focus, draft, NULL);
                            redraw = 1;
                        }
                        break;
                    }

                    /* Assign key when focused on one of the 6 Braille dots */
                    if (focus >= 0 && focus < 6 && !TuxInput_IsModifierKey(key) && key >= 0x21 && key <= 0x7E)
                    {
                        char ch = (char)key;
                        int dup = -1;

                        if (ch >= 'A' && ch <= 'Z')
                            ch = (char)(ch + ('a' - 'A'));

                        if (ch == 'g' || ch == ';')
                        {
                            char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
                            snprintf(status_msg, sizeof(status_msg),
                                     _("Key %c is reserved and cannot be used."), up);
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                            redraw = 1;
                            break;
                        }

                        for (i = 0; i < 6; i++)
                        {
                            if (i != focus && draft[i] == ch)
                            {
                                dup = i;
                                break;
                            }
                        }

                        if (dup >= 0)
                        {
                            char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
                            snprintf(status_msg, sizeof(status_msg),
                                     _("Key %c is already used for dot %d."), up, dup + 1);
                            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", status_msg);
                            redraw = 1;
                        }
                        else
                        {
                            char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
                            draft[focus] = ch;
                            snprintf(status_msg, sizeof(status_msg),
                                     _("Dot %d set to %c."), focus + 1, up);
                            focus = (focus < 5) ? (focus + 1) : FOCUS_SAVE;
                            braille_announce_focus(focus, draft, status_msg);
                            redraw = 1;
                        }
                    }
                    break;
                }

                default:
                    break;
            }
            have_ev = SDL_PollEvent(&ev);
        }

        if (!stop && redraw)
        {
            SDL_Rect r;
            int row_y;
            int row_step;
            float scale_y;
            int title_sz, inst_sz, row_sz, status_sz, btn_sz;
            SDL_Surface *bkg;

            surf_screen = T4K_GetScreen();
            if (!surf_screen)
                break;

            scale_y = (float)surf_screen->h / 480.0f;
            if (scale_y < 1.0f) scale_y = 1.0f;
            if (scale_y > 1.6f) scale_y = 1.6f;

            title_sz  = (int)(24 * scale_y);
            inst_sz   = (int)(13 * scale_y);
            row_sz    = (int)(20 * scale_y);
            status_sz = (int)(15 * scale_y);
            btn_sz    = (int)(20 * scale_y);

            if (surf_screen->w != last_w || surf_screen->h != last_h)
            {
                if (title_surf) { SDL_FreeSurface(title_surf); title_surf = NULL; }
                if (inst_surf)  { SDL_FreeSurface(inst_surf);  inst_surf = NULL; }
                title_surf = BlackOutline(_("Setup Braille Keys"), title_sz, &yellow);
                inst_surf  = BlackOutline(_("Press a key for dots 1-6. Tab/Arrows move, Enter activates, Esc cancels."), inst_sz, &white);
                last_w = surf_screen->w;
                last_h = surf_screen->h;
            }

            bkg = CurrentBkgd();
            if (bkg)
            {
                if (bkg->w == surf_screen->w && bkg->h == surf_screen->h)
                    SDL_BlitSurface(bkg, NULL, surf_screen, NULL);
                else
                    SDL_BlitSurfaceScaled(bkg, NULL, surf_screen, NULL, SDL_SCALEMODE_LINEAR);
            }
            else
            {
                SDL_FillRect(surf_screen, NULL, SDL_MapSurfaceRGB(surf_screen, 0, 0, 0));
            }

            if (title_surf)
            {
                r.x = (surf_screen->w - title_surf->w) / 2;
                r.y = (int)(20 * scale_y);
                r.w = title_surf->w;
                r.h = title_surf->h;
                SDL_BlitSurface(title_surf, NULL, surf_screen, &r);
            }

            if (inst_surf)
            {
                r.x = (surf_screen->w - inst_surf->w) / 2;
                r.y = (int)(60 * scale_y);
                r.w = inst_surf->w;
                r.h = inst_surf->h;
                SDL_BlitSurface(inst_surf, NULL, surf_screen, &r);
            }

            {
                int top_margin = (int)(105 * scale_y);
                int bottom_margin = (int)(125 * scale_y);
                int avail = surf_screen->h - top_margin - bottom_margin;
                row_step = avail / 6;
                if (row_step < 34) row_step = 34;
                if (row_step > 72) row_step = 72;
                row_y = top_margin;
            }

            for (i = 0; i < 6; i++)
            {
                char line_buf[64];
                char ch = draft[i];
                char def_ch = DEFAULT_BRAILLE_KEYS[i];
                char up = (ch >= 'a' && ch <= 'z') ? (char)(ch - ('a' - 'A')) : ch;
                char def_up = (def_ch >= 'a' && def_ch <= 'z') ? (char)(def_ch - ('a' - 'A')) : def_ch;
                SDL_Surface *row_surf;

                snprintf(line_buf, sizeof(line_buf),
                         _("Dot %d (default %c):  [ %c ]"), i + 1, def_up, up);
                row_surf = BlackOutline(line_buf, row_sz, (focus == i) ? &yellow : &white);
                if (row_surf)
                {
                    dot_rects[i].x = (surf_screen->w - row_surf->w) / 2;
                    dot_rects[i].y = row_y + i * row_step;
                    dot_rects[i].w = row_surf->w;
                    dot_rects[i].h = row_surf->h;
                    SDL_BlitSurface(row_surf, NULL, surf_screen, &dot_rects[i]);
                    SDL_FreeSurface(row_surf);
                }
            }

            if (status_msg[0] != '\0')
            {
                SDL_Surface *st_surf = BlackOutline(status_msg, status_sz, &yellow);
                if (st_surf)
                {
                    r.x = (surf_screen->w - st_surf->w) / 2;
                    r.y = row_y + 6 * row_step + (int)(6 * scale_y);
                    r.w = st_surf->w;
                    r.h = st_surf->h;
                    SDL_BlitSurface(st_surf, NULL, surf_screen, &r);
                    SDL_FreeSurface(st_surf);
                }
            }

            {
                int base_bw = 180;
                int base_bh = 52;
                int bw = (int)(base_bw * scale_y);
                int bh = (int)(base_bh * scale_y);
                int gap = (int)(24 * scale_y);
                int total_w = 3 * bw + 2 * gap;
                int btn_y = surf_screen->h - bh - (int)(24 * scale_y);
                int start_x;

                if (total_w > surf_screen->w - 20)
                {
                    bw = (surf_screen->w - 20 - 2 * gap) / 3;
                    total_w = 3 * bw + 2 * gap;
                }
                start_x = (surf_screen->w - total_w) / 2;

                for (i = 0; i < 3; i++)
                {
                    SDL_Surface *lbl;
                    int is_sel = (focus == FOCUS_SAVE + i);

                    btn_rects[i].x = start_x + i * (bw + gap);
                    btn_rects[i].y = btn_y;
                    btn_rects[i].w = bw;
                    btn_rects[i].h = bh;

                    if (btn_img)
                        SDL_BlitSurfaceScaled(btn_img, NULL, surf_screen, &btn_rects[i], SDL_SCALEMODE_LINEAR);

                    lbl = BlackOutline(btn_labels[i], btn_sz, is_sel ? &yellow : &white);
                    if (lbl)
                    {
                        r.x = btn_rects[i].x + (bw - lbl->w) / 2;
                        r.y = btn_rects[i].y + (bh - lbl->h) / 2;
                        r.w = lbl->w;
                        r.h = lbl->h;
                        SDL_BlitSurface(lbl, NULL, surf_screen, &r);
                        SDL_FreeSurface(lbl);
                    }
                }
            }

            T4K_PresentScreen();
            redraw = 0;
        }
    }

    if (btn_img) SDL_FreeSurface(btn_img);
    if (title_surf) SDL_FreeSurface(title_surf);
    if (inst_surf) SDL_FreeSurface(inst_surf);
    FreeBothBkgds();

    TuxInput_Resume(settings.braille != 0);
}
