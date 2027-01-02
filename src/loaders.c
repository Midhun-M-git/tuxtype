/*
   loaders.c:
   
   Functions to load multimedia for Tux Typing.

   Copyright 2000, 2003, 2007, 2008, 2009, 2010.
   Authors: Sam Hart, Jesse Andrews, David Bruce.
   
   Project email: <tux4kids-tuxtype-dev@lists.alioth.debian.org>
   Project website: http://tux4kids.alioth.debian.org

   loaders.c is part of Tux Typing, a.k.a "tuxtype".

Tux Typing is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3 of the License, or
(at your option) any later version.

Tux Typing is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/



#include "globals.h"
#include "funcs.h"
#include "SDL_extras.h"
#include "mysetenv.h"
#include "braille.h"

static SDL_Surface* bkgd_orig = NULL;
static SDL_Surface* scaled_bkgd = NULL;

/* Local function prototypes: */
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif
static int max(int n1, int n2);
//static SDL_Surface* flip(SDL_Surface *in, int x, int y);

/* Returns 1 if valid file, 2 if valid dir, 0 if neither: */
int CheckFile(const char* file)
{
  FILE* fp = NULL;
  DIR* dp = NULL;

  if (!file)
  {
    fprintf(stderr, "CheckFile(): invalid char* argument!");
    return 0;
  }

  DEBUGCODE {fprintf(stderr, "CheckFile() - checking: %s\n", file);} 

  dp = opendir(file);
  if (dp)
  {
    LOG("Opened successfully as DIR\n");

    closedir(dp);
    return 2;
  }

  fp = fopen(file, "r");
  if (fp)
  {
    LOG("Opened successfully as FILE\n");
    fclose(fp);
    return 1;
  }

  LOG("Unable to open as either FILE or DIR\n");
  return 0;
}


static int try_tts_voice(const char *code)
{
  char buf[16];
  snprintf(buf, sizeof(buf), "%s", code);
  return T4K_Tts_set_voice(buf);
}

/* Select the best available TTS voice for the current language without ever
 * disabling the user's TTS preference. Falls back to related voices or "en"
 * so screen-reader/blind users never lose speech when changing languages. */
int SetTTSVoiceForCurrentLang(void)
{
  char lang_code[16];
  int k = 0;

  if (settings.use_english || settings.theme_locale_name[0] == '\0' ||
      strcmp(settings.theme_locale_name, "C") == 0 ||
      strncmp(settings.theme_locale_name, "C.", 2) == 0 ||
      strncmp(settings.theme_locale_name, "POSIX", 5) == 0)
  {
    snprintf(lang_code, sizeof(lang_code), "en");
  }
  else
  {
    while (settings.theme_locale_name[k] &&
           settings.theme_locale_name[k] != '_' &&
           settings.theme_locale_name[k] != '.' &&
           k < (int)sizeof(lang_code) - 1)
    {
      lang_code[k] = settings.theme_locale_name[k];
      k++;
    }
    lang_code[k] = '\0';

    if (lang_code[0] == '\0')
      snprintf(lang_code, sizeof(lang_code), "en");
  }

  /* Handle theme locale code quirks where libt4k_common's 2-char fallback
   * would miss the real voice or pick an unrelated language:
   *  - "ee" (eesti theme uses ee.po) -> "et" (Estonian voice in espeak-ng)
   *  - "ast" (Asturian) -> avoid 2-char fallback to "as" (Assamese)
   *  - "nn" (Norwegian Nynorsk) -> fall back to "nb" (Bokmal) if missing */
  if (strcmp(lang_code, "ee") == 0)
  {
    if (try_tts_voice("et"))
      return 1;
  }
  else if (strcmp(lang_code, "ast") == 0)
  {
    if (try_tts_voice("es"))
      return 1;
    if (try_tts_voice("en"))
      return 1;
    return 0;
  }
  else if (try_tts_voice(lang_code))
  {
    return 1;
  }

  if (strcmp(lang_code, "nn") == 0 && try_tts_voice("nb"))
    return 1;

  if (strcmp(lang_code, "en") != 0 && try_tts_voice("en"))
    return 1;

  return 0;
}


/* FIXME not sure we need to call *textdomain() functions again here  */
/* FIXME need to read language's font name, if needed - e.g. Russian. */
/* also should have return value reflect success or failure.     */
void LoadLang(void)
{
  char *s1, *s2, *s3, *s4;
  char lang_chain[64];
  char lang_code[16];
  int k = 0;

  extern int _nl_msg_cat_cntr;

  /* Extract base language code before '_' or '.' (e.g. "fr" from "fr_FR.utf8") */
  while (settings.theme_locale_name[k] && settings.theme_locale_name[k] != '_' && settings.theme_locale_name[k] != '.' && k < sizeof(lang_code) - 1)
  {
    lang_code[k] = settings.theme_locale_name[k];
    k++;
  }
  lang_code[k] = '\0';

  if (settings.use_english || settings.theme_locale_name[0] == '\0')
  {
    my_setenv("LANGUAGE", "en");
    my_setenv("LC_ALL", "C");
    my_setenv("LANG", "C");
  }
  else
  {
    if (strcmp(lang_code, settings.theme_locale_name) != 0 && lang_code[0] != '\0')
      snprintf(lang_chain, sizeof(lang_chain), "%s:%s:en", settings.theme_locale_name, lang_code);
    else
      snprintf(lang_chain, sizeof(lang_chain), "%s:en", settings.theme_locale_name);

    my_setenv("LANGUAGE", lang_chain);
    my_setenv("LC_ALL", settings.theme_locale_name);
    my_setenv("LANG", settings.theme_locale_name);
  }

  s1 = setlocale(LC_ALL, settings.use_english ? "C" : settings.theme_locale_name);

  char localepath[FNLEN];
  snprintf(localepath, FNLEN - 1, "%s/locale", settings.default_data_path);
  if (CheckFile(localepath))
    s2 = bindtextdomain(PACKAGE, localepath);
  else
    s2 = bindtextdomain(PACKAGE, TUXLOCALE);
  s3 = bind_textdomain_codeset(PACKAGE, "UTF-8");
  s4 = textdomain(PACKAGE);

  /* Invalidate GNU gettext cached message catalogs so new LANGUAGE is loaded */
  _nl_msg_cat_cntr++;

  DEBUGCODE
  {
    fprintf(stderr, "PACKAGE = %s\n", PACKAGE);
    fprintf(stderr, "TUXLOCALE = %s\n", TUXLOCALE);
    fprintf(stderr, "setlocale(LC_ALL, %s) returned: %s\n", settings.use_english ? "C" : settings.theme_locale_name, s1 ? s1 : "(null)");
    fprintf(stderr, "bindtextdomain(PACKAGE, TUXLOCALE) returned: %s\n", s2 ? s2 : "(null)");
    fprintf(stderr, "bind_textdomain_codeset(PACKAGE, \"UTF-8\") returned: %s\n", s3 ? s3 : "(null)");
    fprintf(stderr, "textdomain(PACKAGE) returned: %s\n", s4 ? s4 : "(null)");
    fprintf(stderr, "gettext(\"Fish Cascade\"): %s\n\n", gettext("Fish Cascade"));
  }

  /* Loading braille Map */
  if (settings.braille)
  {
    /* If map not found then disable braille mode */
    if (braille_load_theme_map(settings.theme_name, settings.use_english) == 0)
    {
      T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s",
        gettext("Braille mode is not available for this language. Braille disabled!"));
      DEBUGCODE { fprintf(stderr, "Braille disabled!\n"); }
      settings.braille = 0;
    }
  }

  /* Setting TTS language: fall back to a related voice or English rather than
   * ever turning off TTS automatically (blind users depend on speech staying
   * active unless they explicitly toggle it off). */
  if (!SetTTSVoiceForCurrentLang())
  {
    DEBUGCODE { fprintf(stderr, "LoadLang(): could not set TTS voice or English fallback\n"); }
  }
  text_to_speech_status = settings.tts;
  T4K_Tts_set_status(settings.tts);

  return;
}


int max(int n1, int n2)
{
  return (n1 > n2 ? n1 : n2);
}


#ifdef HAVE_RSVG
/***********************
    SVG related functions
************************/
#include<librsvg/rsvg.h>
#include<librsvg/rsvg-cairo.h>

/* Load an SVG file and resize it to given dimensions.
   if width or height is set to 0 no resizing is applied
   (partly based on TuxPaint's SVG loading function) */
SDL_Surface* LoadSVGOfDimensions(char* filename, int width, int height)
{
  cairo_surface_t* temp_surf;
  cairo_t* context;
  RsvgHandle* file_handle;
  RsvgDimensionData dimensions;
  SDL_Surface* dest;
  float scale_x;
  float scale_y;
  int bpp = 32;
  Uint32 Rmask, Gmask, Bmask, Amask;

  DEBUGCODE{
    fprintf(stderr, "LoadSVGOfDimensions(): looking for %s\n", filename);
  }

  rsvg_init();

  file_handle = rsvg_handle_new_from_file(filename, NULL);
  if(file_handle == NULL)
  {
    DEBUGCODE{
      fprintf(stderr, "LoadSVGOfDimensions(): file %s not found\n", filename);
    }
    rsvg_term();
    return NULL;
  }

  rsvg_handle_get_dimensions(file_handle, &dimensions);
  DEBUGCODE{
    fprintf(stderr, "SVG is %d x %d\n", dimensions.width, dimensions.height);
  }

  if (dimensions.width <= 0 || dimensions.height <= 0)
  {
    g_object_unref(file_handle);
    rsvg_term();
    return NULL;
  }

  if (dimensions.width <= 0 || dimensions.height <= 0)
  {
    g_object_unref(file_handle);
    rsvg_term();
    return NULL;
  }

  if(width <= 0 || height <= 0)
  {
    width = dimensions.width;
    height = dimensions.height;
    scale_x = 1.0;
    scale_y = 1.0;
  }
  else
  {
    scale_x = (float)width / dimensions.width;
    scale_y = (float)height / dimensions.height;
  }

  /* FIXME: We assume that our bpp = 32 */

  /* rmask, gmask, bmask, amask defined in SDL_extras.h do not work !
     are those (taken from TuxPaint) dependent on endianness ? */
  Rmask = 0x00ff0000;
  Gmask = 0x0000ff00;
  Bmask = 0x000000ff;
  Amask = 0xff000000;

  dest = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888);
  if (!dest)
  {
    g_object_unref(file_handle);
    rsvg_term();
    return NULL;
  }

  if (!SDL_LockSurface(dest))
  {
    SDL_FreeSurface(dest);
    g_object_unref(file_handle);
    rsvg_term();
    return NULL;
  }
  temp_surf = cairo_image_surface_create_for_data(dest->pixels,
        CAIRO_FORMAT_ARGB32, dest->w, dest->h, dest->pitch);
  if (!temp_surf || cairo_surface_status(temp_surf) != CAIRO_STATUS_SUCCESS)
  {
    SDL_UnlockSurface(dest);
    SDL_FreeSurface(dest);
    if (temp_surf)
      cairo_surface_destroy(temp_surf);
    g_object_unref(file_handle);
    rsvg_term();
    return NULL;
  }

  context = cairo_create(temp_surf);
  if(!context || cairo_status(context) != CAIRO_STATUS_SUCCESS)
  {
    DEBUGCODE{
      fprintf(stderr, "LoadSVGOfDimensions(): error rendering SVG from %s\n", filename);
    }
    SDL_UnlockSurface(dest);
    SDL_FreeSurface(dest);
    if (context)
      cairo_destroy(context);
    g_object_unref(file_handle);
    cairo_surface_destroy(temp_surf);
    rsvg_term();
    return NULL;
  }

  cairo_scale(context, scale_x, scale_y);
  rsvg_handle_render_cairo(file_handle, context);

  SDL_UnlockSurface(dest);

  g_object_unref(file_handle);
  cairo_surface_destroy(temp_surf);
  cairo_destroy(context);
  rsvg_term();

  return dest;
}

#endif

/***********************
        LoadImageFromFile : Simply load an image from given file
        or its SVG equivalent (if present). Return NULL if loading failed.
************************/
SDL_Surface* LoadImageFromFile(char *datafile)
{
  SDL_Surface* tmp_pic = NULL;

#ifdef HAVE_RSVG
  char svgfn[PATH_MAX];
#endif

  DEBUGCODE{
    fprintf(stderr, "LoadImageFromFile(): looking in %s\n", datafile);
  }

#ifdef HAVE_RSVG
  /* This is just an ugly workaround to test SVG
     before any scaling routines are implemented */

  /* change extension into .svg */
  char* dotpos = strrchr(datafile, '.');
  if (dotpos && (size_t)(dotpos - datafile) < sizeof(svgfn) - 5) //will be NULL if '.' not found:
  {
    size_t prefix_len = (size_t)(dotpos - datafile);
    memcpy(svgfn, datafile, prefix_len);
    memcpy(svgfn + prefix_len, ".svg", 5);

    /* try to load an SVG equivalent */
    tmp_pic = LoadSVGOfDimensions(svgfn, 0, 0);
  }
#endif

  if(tmp_pic == NULL)
    /* Try to load image with SDL_image: */
    tmp_pic = IMG_Load(datafile);

  return tmp_pic;
}

/***********************
	LoadImage : Load an image and set transparent if requested
************************/
SDL_Surface* LoadImage(const char* datafile, int mode)
{
  SDL_Surface* tmp_pic = NULL, *final_pic = NULL;
  char fn[FNLEN];

  /* Look for image under theme path if desired: */
  if (!settings.use_english && !(mode & IMG_NO_THEME))
  {
    snprintf(fn, sizeof(fn), "%s/images/%s", settings.theme_data_path, datafile);

    tmp_pic = LoadImageFromFile(fn);
    if (tmp_pic != NULL)
      {}
    else
      DEBUGCODE { fprintf(stderr, "Warning: graphics file %s could not be loaded\n", fn);}
  }

  /* If we don't have a valid image yet, try the default path: */
  if (!tmp_pic)
  {
    snprintf(fn, sizeof(fn), "%s/images/%s", settings.default_data_path, datafile);

    tmp_pic = LoadImageFromFile(fn);
    if (tmp_pic != NULL)
      {}
    else
      DEBUGCODE { fprintf(stderr, "Warning: graphics file %s could not be loaded\n", fn);}
  }

  /* NOTE changed this so we just return NULL instead of exiting - DSB   */
  /* Couldn't load image - action depends on whether image is essential: */
  if (!tmp_pic)
  {
    { 
      DEBUGCODE { fprintf(stderr, "Warning - could not load graphics file %s\n", datafile);}
      return NULL;
    }
  }


  /* If we get to here, success - setup the image in the proper format: */

  switch (mode & IMG_MODES)
  {
    case IMG_REGULAR:
    { 
      final_pic = SDL_DisplayFormat(tmp_pic);
      SDL_FreeSurface(tmp_pic);
      break;
    }

    case IMG_ALPHA:
    {
      final_pic = SDL_DisplayFormatAlpha(tmp_pic);
      SDL_FreeSurface(tmp_pic);
      break;
    }

    case IMG_COLORKEY:
    {
      bool locked = SDL_LockSurface(tmp_pic);
      SDL_SetColorKey(tmp_pic,
                      (SDL_SRCCOLORKEY | SDL_RLEACCEL),
                      SDL_MapSurfaceRGB(tmp_pic, 255, 255, 0));
      if (locked)
        SDL_UnlockSurface(tmp_pic);
      final_pic = SDL_DisplayFormat(tmp_pic);
      SDL_FreeSurface(tmp_pic);
      break;
    }

    default:
    {
      LOG ("Image mode not recognized\n");
      SDL_FreeSurface(tmp_pic);
      break;
    }
  }

//  LOG( "LoadImage(): Done\n" );

  return (final_pic);
}



static SDL_Surface* scale_bkgd_for_screen(SDL_Surface* orig, SDL_Surface* scr)
{
  SDL_Surface* dst = NULL;

  if (!orig || !scr || scr->w <= 0 || scr->h <= 0)
    return NULL;

  dst = SDL_CreateSurface(scr->w, scr->h, scr->format);
  if (!dst)
    return NULL;

  SDL_SetSurfaceBlendMode(orig, SDL_BLENDMODE_NONE);
  SDL_SetSurfaceBlendMode(dst, SDL_BLENDMODE_NONE);

  if (!SDL_BlitSurfaceScaled(orig, NULL, dst, NULL, SDL_SCALEMODE_LINEAR))
  {
    SDL_Surface* fallback = zoom(orig, scr->w, scr->h);
    SDL_FreeSurface(dst);
    if (fallback)
      SDL_SetSurfaceBlendMode(fallback, SDL_BLENDMODE_NONE);
    return fallback;
  }

  return dst;
}

int LoadBothBkgds(const char* datafile)
{
  int ret = 0;
  SDL_Surface* scr = T4K_GetScreen();
  if (!scr)
    scr = screen;

  FreeBothBkgds();

  LOG("Entering LoadBothBkgds()\n");

  bkgd_orig = LoadImage(datafile, IMG_REGULAR);
  if (!bkgd_orig)
    return 0;

  if (scr && scr->w > 0 && scr->h > 0)
  {
    if (bkgd_orig->w == scr->w && bkgd_orig->h == scr->h && bkgd_orig->format == scr->format)
    {
      scaled_bkgd = bkgd_orig;
      ret = 1;
    }
    else
    {
      scaled_bkgd = scale_bkgd_for_screen(bkgd_orig, scr);
      if (scaled_bkgd)
        ret = 1;
    }
  }

  return ret;
}


SDL_Surface* CurrentBkgd(void)
{
  SDL_Surface* scr = T4K_GetScreen();
  if (!scr)
    scr = screen;
  if (!scr)
    return NULL;

  if (!bkgd_orig)
    return scaled_bkgd;

  if (!scaled_bkgd || scaled_bkgd->w != scr->w || scaled_bkgd->h != scr->h ||
      scaled_bkgd->format != scr->format)
  {
    SDL_Surface* new_scaled = NULL;
    if (bkgd_orig->w == scr->w && bkgd_orig->h == scr->h && bkgd_orig->format == scr->format)
      new_scaled = bkgd_orig;
    else
      new_scaled = scale_bkgd_for_screen(bkgd_orig, scr);

    if (new_scaled)
    {
      if (scaled_bkgd && scaled_bkgd != bkgd_orig)
        SDL_FreeSurface(scaled_bkgd);
      scaled_bkgd = new_scaled;
    }
  }

  return scaled_bkgd ? scaled_bkgd : bkgd_orig;
}

void FreeBothBkgds(void)
{
  if (scaled_bkgd && scaled_bkgd != bkgd_orig)
    SDL_FreeSurface(scaled_bkgd);
  scaled_bkgd = NULL;

  if (bkgd_orig)
    SDL_FreeSurface(bkgd_orig);
  bkgd_orig = NULL;
}


sprite* FlipSprite(sprite* in, int X, int Y ) {
	sprite* out;
	int nf;

	if (!in)
		return NULL;
	out = calloc(1, sizeof(sprite));
	if (!out)
		return NULL;
	if (in->default_img != NULL)
		out->default_img = Flip( in->default_img, X, Y );
	nf = in->num_frames;
	if (nf < 0) nf = 0;
	if (nf > MAX_SPRITE_FRAMES) nf = MAX_SPRITE_FRAMES;
	for ( out->num_frames = 0; out->num_frames < nf; out->num_frames++ )
		if (in->frame[out->num_frames])
			out->frame[out->num_frames] = Flip( in->frame[out->num_frames], X, Y );
	out->cur = 0;
	return out;
}

sprite* LoadSprite(const char* name, int MODE ) {
	sprite *new_sprite;
	char fn[FNLEN];
	int x;

	if (!name)
		return NULL;

	new_sprite = calloc(1, sizeof(sprite));
	if (!new_sprite)
		return NULL;
	new_sprite->cur = 0;
	new_sprite->num_frames = MAX_SPRITE_FRAMES;

	if (snprintf(fn, sizeof(fn), "%sd.png", name) < (int)sizeof(fn))
		new_sprite->default_img = LoadImage( fn, MODE|IMG_NOT_REQUIRED );
	for (x = 0; x < MAX_SPRITE_FRAMES; x++) {
		if (snprintf(fn, sizeof(fn), "%s%d.png", name, x) >= (int)sizeof(fn)) {
			new_sprite->num_frames = x;
			break;
		}
		new_sprite->frame[x] = LoadImage( fn, MODE|IMG_NOT_REQUIRED );
		if ( new_sprite->frame[x] == NULL ) {
			new_sprite->cur = 0;
			new_sprite->num_frames = x;
			break;
		}
	}

	DEBUGCODE {
		fprintf( stderr, "loading sprite %s - contains %d frames\n",
		        name, new_sprite->num_frames );
	}

	return new_sprite;
}

void FreeSprite(sprite* gfx )
{
  int x;

  if (!gfx)
    return;
 
  for (x = 0; x < gfx->num_frames; x++)
  {
    if (gfx->frame[x])
      SDL_FreeSurface(gfx->frame[x]);
  }
  if (gfx->default_img)
    SDL_FreeSurface(gfx->default_img);
  free(gfx);
}

/***************************
	LoadSound : Load a sound/music patch from a file.
****************************/
Mix_Chunk* LoadSound(const char* datafile )
{ 
  Mix_Chunk* tempChunk = NULL;
  char fn[FNLEN];

  /* First look under theme path if desired: */
  if (!settings.use_english)
  {
    if (snprintf(fn, sizeof(fn), "%s/sounds/%s", settings.theme_data_path, datafile) < (int)sizeof(fn))
    {
      tempChunk = Mix_LoadWAV(fn);
      if (tempChunk)
        return tempChunk;
    }
  }

  /* If nothing loaded yet, try default path: */
  if (!tempChunk)
  {
    if (snprintf(fn, sizeof(fn), "%s/sounds/%s", settings.default_data_path, datafile) < (int)sizeof(fn))
    {
      tempChunk = Mix_LoadWAV(fn);
      if (tempChunk)
        return tempChunk;
    }
  }
  // We never want to get here...
  fprintf(stderr, "LoadSound() - could not load %s\n", datafile);
  return NULL;
}


/************************
	LoadMusic : Load
	music from a datafile
*************************/
Mix_Music* LoadMusic(const char* datafile )
{ 
  Mix_Music* temp_music = NULL;
  char fn[FNLEN];

  /* First look under theme path if desired: */
  if (!settings.use_english)
  {
    if (snprintf(fn, sizeof(fn), "%s/sounds/%s", settings.theme_data_path, datafile) < (int)sizeof(fn))
    {
      temp_music = Mix_LoadMUS(fn);
      if (temp_music)
        return temp_music;
    }
  }

  /* If nothing loaded yet, try default path: */
  if (!temp_music)
  {
    if (snprintf(fn, sizeof(fn), "%s/sounds/%s", settings.default_data_path, datafile) < (int)sizeof(fn))
      temp_music = Mix_LoadMUS(fn);
    return temp_music;
  }
  // We never want to get here...
  return temp_music;
}
