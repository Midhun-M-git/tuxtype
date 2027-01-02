/*
   theme.c:

   Theme- (mainly language-) related code.
   
   Copyright 2003, 2007, 2008, 2009, 2010.
   Authors: Jesse Andrews, David Bruce, Mobin Mohan.
   Project email: <tux4kids-tuxtype-dev@lists.alioth.debian.org>
   Project website: http://tux4kids.alioth.debian.org

   theme.c is part of Tux Typing, a.k.a "tuxtype".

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



#include <ctype.h>
#include "globals.h"
#include "funcs.h"
#include "SDL_extras.h"


#define MAX_LANGUAGES 100



void ChooseTheme(void)
{
  SDL_Surface* titles[MAX_LANGUAGES] = {NULL};
  SDL_Surface* select[MAX_LANGUAGES] = {NULL};
  SDL_Surface* left = NULL;
  SDL_Surface* right = NULL;
  SDL_Surface* world = NULL;
  SDL_Surface* map = NULL;
  SDL_Surface* photo = NULL;
  SDL_Rect leftRect, rightRect;
  SDL_Rect worldRect, photoRect;
  SDL_Rect titleRects[8];

  int stop = 0;
  int loc = 0;
  int old_loc = 1;
  int redraw = 1;

  int themes = 1;
  int i;
  char fn[FNLEN];
  char themeNames[MAX_LANGUAGES][FNLEN];
  char themePaths[MAX_LANGUAGES][FNLEN];

  int old_use_english;
  char old_theme_path[FNLEN];

  DIR* themesDir = NULL;
  struct dirent* themesFile = NULL;

  /* save previous settings in case we back out: */
  char old_theme_name[FNLEN];
  old_use_english = settings.use_english;
  strncpy(old_theme_path, settings.theme_data_path, FNLEN - 1);
  old_theme_path[FNLEN - 1] = '\0';
  strncpy(old_theme_name, settings.theme_name, FNLEN - 1);
  old_theme_name[FNLEN - 1] = '\0';

  snprintf(fn, sizeof(fn), "%s/themes/", settings.default_data_path);
  themesDir = opendir(fn);

  if (!themesDir)
  {
    fprintf(stderr, "ChooseTheme() - cannot open themes directory!");
    return;
  }

  do  /* Iterate until readdir() returns NULL: */
  {
    themesFile = readdir(themesDir);
    if (!themesFile)
      break;

    /* we ignore any hidden file and CVS */
    if (themesFile->d_name[0] == '.') 
      continue;
    if (strcmp("CVS", themesFile->d_name)==0)
      continue;

    /* check to see if it is a directory */
    if (snprintf(fn, sizeof(fn), "%s/themes/%s", settings.default_data_path, themesFile->d_name) >= (int)sizeof(fn))
      continue;

    /* CheckFile() returns 2 if dir, 1 if file, 0 if neither: */
    if (CheckFile(fn) == 2 && themes < MAX_LANGUAGES)
    {
      /* HACK: we should get the names from file :) */
      strncpy(themeNames[themes], themesFile->d_name, FNLEN - 1);
      themeNames[themes][FNLEN - 1] = '\0';
      /* Make sure theme name is capitalized: */
      themeNames[themes][0] = (char)toupper((unsigned char)themeNames[themes][0]);
      strncpy(themePaths[themes], themesFile->d_name, FNLEN - 1);
      themePaths[themes][FNLEN - 1] = '\0';
      themes++;
    }
  } while (1);

  closedir(themesDir);

  settings.use_english = 1;

  titles[0] = BlackOutline( "English", DEFAULT_MENU_FONT_SIZE, &white );
  select[0] = BlackOutline( "English", DEFAULT_MENU_FONT_SIZE, &yellow);
  for (i = 1; i < themes; i++)
  {
    titles[i] = BlackOutline( themeNames[i], DEFAULT_MENU_FONT_SIZE, &white );
    select[i] = BlackOutline( themeNames[i], DEFAULT_MENU_FONT_SIZE, &yellow);
  }

  LoadBothBkgds("main_bkg.png");

  world = LoadImage("world.png", IMG_ALPHA);
  left = LoadImage("left.png", IMG_ALPHA);
  right = LoadImage("right.png", IMG_ALPHA);

  if (!world || !left || !right || !CurrentBkgd())
  {
    fprintf(stderr, "ChooseTheme() - could not load needed image.\n");
    for (i = 0; i < themes; i++)
    {
      if (titles[i]) SDL_FreeSurface(titles[i]);
      if (select[i]) SDL_FreeSurface(select[i]);
      titles[i] = select[i] = NULL;
    }
    if (world) SDL_FreeSurface(world);
    if (left) SDL_FreeSurface(left);
    if (right) SDL_FreeSurface(right);
    world = left = right = NULL;
    settings.use_english = old_use_english;
    return;
  }

  worldRect.x = screen->w - world->w;
  worldRect.w = world->w;
  worldRect.y = 10;
  worldRect.h = world->h;

  leftRect.w = left->w;
  leftRect.h = left->h;
  leftRect.x = 160 - 80 - (leftRect.w/2);
  leftRect.y = 430;

  rightRect.w = right->w;
  rightRect.h = right->h;
  rightRect.x = 160 + 80 - (rightRect.w/2); 
  rightRect.y = 430;

  /* set initial rect sizes */
  titleRects[0].y = 30;
  titleRects[0].w = titleRects[0].h = titleRects[0].x = 0;
  for (i = 1; i < 8; i++)
  {
    titleRects[i].y = titleRects[i - 1].y + 50;
    titleRects[i].w = titleRects[i].h = titleRects[i].x = 0;
  }

  settings.use_english = old_use_english;

  while (!stop)
  {
    while (SDL_PollEvent(&event))
    {
      if (HandleWindowResizeEvent(&event))
      {
        redraw = 1;
        continue;
      }
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
          {
            SDL_Event qe = { .type = SDL_EVENT_QUIT };
            if (old_use_english)
              SetupPaths(NULL);
            else
              SetupPaths(old_theme_name);
            SDL_PushEvent(&qe);
            stop = 1;
          }
          break;

        case SDL_EVENT_MOUSE_MOTION:
          for (i = 0; (i < 8) && (loc - (loc%8) + i < themes); i++)
            if (inRect( titleRects[i], event.motion.x, event.motion.y ))
            {
              loc = loc-(loc%8)+i;
              break;
            }

          break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN: 
          if (inRect( leftRect, event.button.x, event.button.y )) 
            if (loc-(loc%8)-8 >= 0)
            {
              loc=loc-(loc%8)-8;
              break;
            }

          if (inRect( rightRect, event.button.x, event.button.y )) 
            if (loc-(loc%8)+8 < themes)
            {
              loc=loc-(loc%8)+8;
              break;
            }

          for (i=0; (i<8) && (loc-(loc%8)+i<themes); i++) 
            if (inRect(titleRects[i], event.button.x, event.button.y))
            {
              loc = loc-(loc%8)+i;
              if (loc)
              {
                /* --- set theme --- */
                SetupPaths(themePaths[loc]);
              }
              else
              {
                /* --- english --- */
                SetupPaths(NULL);
              }

              stop = 1;
              break;
            }
          break;

        case SDL_EVENT_KEY_DOWN:
          if (event.key.key == SDLK_ESCAPE)
          {
            if (old_use_english)
              SetupPaths(NULL);
            else
              SetupPaths(old_theme_name);
            stop = 1;
            break;
          }

          if (event.key.key == SDLK_RETURN)
          { 
            if (loc)
            {
              /* --- set theme --- */
              SetupPaths(themePaths[loc]);
            }
            else
            {
              /* --- English --- */
              SetupPaths(NULL);
            }

            stop = 1;
            break;
          }


          if ((event.key.key == SDLK_LEFT)
           || (event.key.key == SDLK_PAGEUP))
          {
            if (loc-(loc%8)-8 >= 0) 
              loc=loc-(loc%8)-8;
          }

          if ((event.key.key == SDLK_RIGHT)
           || (event.key.key == SDLK_PAGEDOWN))
          {
            if (loc-(loc%8)+8 < themes)
              loc=(loc-(loc%8)+8);
          }

          if ((event.key.key == SDLK_UP)
	     ||
	      (event.key.key == SDLK_k))
          {
            if (loc > 0)
              loc--;
            else if (themes > 0)
              loc = themes - 1;
          }

          if ((event.key.key == SDLK_DOWN)
	     ||
	      (event.key.key == SDLK_j))
          {
            if (loc + 1 < themes)
              loc++;
            else if (themes > 0)
              loc = 0;
          }

          if (event.key.key == SDLK_TAB && themes > 0)
          {
            if (event.key.mod & SDL_KMOD_SHIFT)
              loc = (loc > 0) ? (loc - 1) : (themes - 1);
            else
              loc = (loc + 1 < themes) ? (loc + 1) : 0;
          }

          if (event.key.key == SDLK_F5 && !event.key.repeat)
            ToggleTTS();

          if (event.key.key == SDLK_F9 && !event.key.repeat)
            ToggleBraille();
          if (event.key.key == SDLK_F10 && !event.key.repeat)
          {
            SwitchScreenMode();
            redraw = 1;
          }
        }
    }

    if (old_loc != loc || redraw)
    {
      int start;
      int list_cx;
      int row_step;

      if (!screen)
        break;

      list_cx = screen->w / 4;
      row_step = (screen->h - 140) / 8;
      if (row_step < 44) row_step = 44;
      if (row_step > 72) row_step = 72;

      worldRect.x = screen->w * 3 / 4 - world->w / 2;
      if (worldRect.x + world->w > screen->w - 16)
        worldRect.x = screen->w - world->w - 16;
      if (worldRect.x < 0)
        worldRect.x = 0;
      worldRect.w = world->w;
      worldRect.y = screen->h / 12;
      worldRect.h = world->h;

      leftRect.x = list_cx - 80 - (leftRect.w / 2);
      leftRect.y = screen->h - 60;
      rightRect.x = list_cx + 80 - (rightRect.w / 2);
      rightRect.y = screen->h - 60;

      for (i = 0; i < 8; i++)
        titleRects[i].y = 30 + i * row_step;

      SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL );
      SDL_BlitSurface( world, NULL, screen, &worldRect );

      if (old_loc != loc)
      {
        if (loc)
          SetupPaths(themePaths[loc]);
        else
          SetupPaths(NULL);
      }

      map = LoadImage( "map.png", IMG_ALPHA|IMG_NOT_REQUIRED );
      if (map)
      {
        SDL_BlitSurface( map, NULL, screen, &worldRect );
        SDL_FreeSurface( map );
      }

      photo = LoadImage( "photo.png", IMG_ALPHA|IMG_NOT_REQUIRED );
      if (photo)
      {
        photoRect.x = screen->w * 3 / 4 - (photo->w / 2);
        photoRect.y = screen->h / 2;
        photoRect.w = photo->w;
        photoRect.h = photo->h;
        SDL_BlitSurface( photo, NULL, screen, &photoRect );
        SDL_FreeSurface( photo );
      }

      start = loc - (loc % 8);

      for (i = start; i<MIN(start+8,themes); i++)
      {
        if (!titles[i] || !select[i])
          continue;
        titleRects[i%8].w = titles[i]->w;
        titleRects[i%8].h = titles[i]->h;
        titleRects[i%8].x = list_cx - (titles[i]->w/2);

        if (i == loc){
          titleRects[i%8].w = select[loc]->w;
          titleRects[i%8].h = select[loc]->h;
          SDL_BlitSurface(select[loc], NULL, screen, &titleRects[i%8]);
		  if (old_loc != loc)
		  {
		    if (loc != 0)
		      T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,"%s",themeNames[loc]);
		    else
		      T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,"English");
		  }
	     }
	     else
	     SDL_BlitSurface(titles[i], NULL, screen, &titleRects[i%8]);
      }

      /* --- draw buttons --- */
      if (start>0) 
        SDL_BlitSurface( left, NULL, screen, &leftRect );

      if (start+8<themes) 
        SDL_BlitSurface( right, NULL, screen, &rightRect );

      T4K_PresentScreen();
      redraw = 0;
    }
    SDL_Delay(40);
    old_loc = loc;
  }

  /* --- clear graphics before quitting --- */ 

  for (i = 0; i<themes; i++)
  {
    SDL_FreeSurface(titles[i]);
    SDL_FreeSurface(select[i]);
  }

  SDL_FreeSurface(world);
  SDL_FreeSurface(left);
  SDL_FreeSurface(right);
  FreeBothBkgds();

}
