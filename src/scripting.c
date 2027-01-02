/*
   scripting.c:

   XML-based scripting for lessons and practice.
   Copyright 2003, 2004, 2007, 2008, 2009, 2010, 2017
   Authors: Jesse Andrews, David Bruce, Matthew Trey, Nalin Sathyan.
   
   Project email: <tux4kids-tuxtype-dev@lists.alioth.debian.org>
   Project website: http://tux4kids.alioth.debian.org

   scripting.c is part of Tux Typing, a.k.a "tuxtype".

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




#include "scripting.h"
#define MAX_LESSONS 100
#include "SDL_extras.h"
#include "convert_utf.h"
#include "scandir.h"

/* Local function prototypes: */
static void clear_items(itemType* i);
static void clear_pages(pageType* p);
static void close_script(void);
static SDL_Color* get_color(const char* in);
static int get_int(const char* in);
static char* get_quote(const char* in);
static char hex2int(char b, char s);
static int load_script(const char* fn);
static void run_script(void);
static int is_xml_file(const struct dirent* xml_dirent);
static void format_lesson_display_name(const char* filename, char* out, size_t out_size);
/************************************************************************/
/*                                                                      */ 
/*         "Public" functions (callable throughout program)             */
/*                                                                      */
/************************************************************************/


void InstructCascade(void)
{
  char fn[FNLEN]; 
  fn[0] = '\0';

  /* Try theme script first: */
  if (!settings.use_english)
    snprintf(fn, sizeof(fn), "%s/scripts/cascade.xml", settings.theme_data_path);

  if (fn[0] != '\0' && load_script( fn ) == 0) /* meaning successful load */
  {
    run_script();
    return;
  }

  /* If unsuccessful, fall back to default (English) script: */
  snprintf(fn, sizeof(fn), "%s/scripts/cascade.xml", settings.default_data_path);
  if (load_script( fn ) != 0)
    return; // bail if any errors occur

  run_script();
}


void InstructLaser(void)
{
  char fn[FNLEN]; 
  fn[0] = '\0';

  /* Try theme script first: */
  if (!settings.use_english)
    snprintf(fn, sizeof(fn), "%s/scripts/laser.xml", settings.theme_data_path);

  if (fn[0] != '\0' && load_script( fn ) == 0) /* meaning successful load */
  {
    run_script();
    return;
  }


  /* If unsuccessful, fall back to default (English) script: */
  snprintf(fn, sizeof(fn), "%s/scripts/laser.xml", settings.default_data_path);
  if (load_script( fn ) != 0)
    return; // bail if any errors occur

  run_script();
}

void ProjectInfo(void)
{
  char fn[FNLEN]; 
  fn[0] = '\0';

  /* Try theme script first: */
  if (!settings.use_english)
    snprintf(fn, sizeof(fn), "%s/scripts/projectInfo.xml", settings.theme_data_path);

  if (fn[0] != '\0' && load_script( fn ) == 0) /* meaning successful load */
  {
    run_script();
    return;
  }

  /* If unsuccessful, fall back to default (English) script: */
  snprintf(fn, sizeof(fn), "%s/scripts/projectInfo.xml", settings.default_data_path);
  if (load_script( fn ) != 0)
    return; // bail if any errors occur

  run_script();
}

/* This is the function that allows the user */
/* to select a lesson from the menu.         */
/* FIXME we ought to display descriptive titles from the lessons, */
/* rather than just the filenames.  We also should consider a     */
/* "gold stars" system like in TuxMath - DSB                      */
int XMLLesson(void)
{
  SDL_Surface* titles[MAX_LESSONS] = {NULL};
  SDL_Surface* select[MAX_LESSONS] = {NULL};
  SDL_Surface* left = NULL, *right = NULL;
  SDL_Rect leftRect, rightRect;
  SDL_Rect titleRects[8];

  int nchars;
  struct dirent **script_list_dirents = NULL;
  int i = 0;
  int scriptIterator = 0;  //Iterator over matching files in script dir
  int scripts = 0;         //Iterator over accepted (& parsed) script files
  int num_scripts = 0;
  char script_path[FNLEN];
  char script_filenames[MAX_LESSONS][FNLEN];
  char script_display_names[MAX_LESSONS][FNLEN];
  char fn[FNLEN];

  int stop = 0;
  int loc = 0;
  int old_loc = 1;
  int redraw = 1;
  int found = 0;


  LOG("Entering XMLLesson():\n");

  /* First look in theme path, if desired: */
  if (!settings.use_english)
  {
	  /* If braille is not enabled or scripts_braille folder does not exist
	   * then select the default theme path */
	  snprintf(script_path, sizeof(script_path), "%s/scripts_braille", settings.theme_data_path);
	  if(!settings.braille || !CheckFile(script_path))
		snprintf(script_path, sizeof(script_path), "%s/scripts", settings.theme_data_path);

    if (CheckFile(script_path))
    {
      DEBUGCODE {fprintf(stderr, "Using theme script dir: %s\n", script_path);}
      found = 1;
    }
  }

  /* Now look in default path if desired or needed: */
  if (!found)
  {
	  /* If braille is not enabled or scripts_braille folder does not exist
	   * then select the default data path */
	  snprintf(script_path, sizeof(script_path), "%s/scripts_braille", settings.default_data_path);
	  if(!settings.braille || !CheckFile(script_path))
		snprintf(script_path, sizeof(script_path), "%s/scripts", settings.default_data_path);

    if (CheckFile(script_path))
    {
      DEBUGCODE { fprintf(stderr, "Using theme script dir: %s\n", script_path); }
      found = 1;
    }
  }

  if (!found)
  {
    fprintf(stderr, "XMLLesson(): Error finding script directory!\n");
    return 0;
  }


  /* If we get to here, we know there is at least a lesson script directory */
  /* but not necessarily any valid files.                              */

  DEBUGCODE { fprintf(stderr, "script_path is: %s\n", script_path); }


  /* create a list of all the .xml files */
  num_scripts = scandir(script_path, &script_list_dirents, is_xml_file, alphasort);

  for (scriptIterator = 0, scripts = 0;
       scriptIterator < num_scripts && scripts < MAX_LESSONS;
       scriptIterator++)
  {
    /* Copy over the filename: */
    nchars = snprintf(script_filenames[scripts], FNLEN, "%s",
                      script_list_dirents[scriptIterator]->d_name);

    /* Skip (actually clobber) any invalid or undesired files: */
    if (nchars < 0 || nchars >= FNLEN)
      continue;
    /* Don't show project info file or instructions files */
    if (strcmp(script_filenames[scripts], "projectInfo.xml") == 0 ||
        strcmp(script_filenames[scripts], "laser.xml") == 0 ||
        strcmp(script_filenames[scripts], "cascade.xml") == 0)
      continue;

    DEBUGCODE
    {
      fprintf(stderr, "Found script file %d:\t%s\n", scripts, script_filenames[scripts]);
    }

    /* Increment the iterator for correctly-parsed lesson files */
    scripts++;
  }

//  DEBUGCODE  
  {
    fprintf(stderr, "Before undesired files screened out:\n");
    for(i = 0; i < num_scripts; i++)
      fprintf(stderr, "script %d filename: %s\n", i,
              script_list_dirents[i]->d_name);
    fprintf(stderr, "After undesired files screened out:\n");
    for(i = 0; i < scripts; i++)
      fprintf(stderr, "script %d filename: %s\n", i,
              script_filenames[i]);
  }


  /* Now free the individual dirents. We do this on a second pass */
  /* because of the "continue" approach used to error handling.   */
  for (scriptIterator = 0; scriptIterator < num_scripts; scriptIterator++)
    free(script_list_dirents[scriptIterator]);
  free(script_list_dirents);

  /* Adjust num_scripts for any skipped files: */
  num_scripts = scripts;

//START OF OLD IMPLEMENTATION
//   num_scripts = 0;
//   script_dir = opendir(script_path);	
//   do
//   {
//     script_file = readdir(script_dir);
//     if (!script_file)
//       break;
// 
//     /* must have at least '.xml' at the end */
//     if (strlen(script_file->d_name) < 5)
//       continue;
// 
//     /* Don't show project info file or instructions files */
//     if (strcmp(script_file->d_name, "projectInfo.xml") == 0 ||
//         strcmp(script_file->d_name, "laser.xml") == 0 ||
//         strcmp(script_file->d_name, "cascade.xml") == 0)
//       continue;
// 
// 
//     if (strcmp(&script_file->d_name[strlen(script_file->d_name) - 4],".xml"))
//       continue;
// 
//     sprintf(script_filenames[num_scripts], "%s", script_file->d_name);
//     num_scripts++;
//     DEBUGCODE { fprintf(stderr, "Adding XML file no. %d: %s\n",
//                 num_scripts, script_filenames[num_scripts]); }
// 
//   } while (1); /* Leave loop when readdir() returns NULL */
// 
//   closedir(script_dir);	

// END OF OLD IMPLEMENTATION



  DEBUGCODE { fprintf(stderr, "Found %d . xml file(s) in script dir\n", num_scripts); }


  /* let the user pick the lesson script */
  for (i = 0; i < num_scripts; i++)
  {
    format_lesson_display_name(script_filenames[i],
                               script_display_names[i],
                               sizeof(script_display_names[i]));
    titles[i] = BlackOutline( script_display_names[i], DEFAULT_MENU_FONT_SIZE, &white );
    select[i] = BlackOutline( script_display_names[i], DEFAULT_MENU_FONT_SIZE, &yellow);
  }

  left = LoadImage("left.png", IMG_ALPHA);
  right = LoadImage("right.png", IMG_ALPHA);
  LoadBothBkgds("main_bkg.png");

  /* Get out if needed surface not loaded successfully: */
  if (!CurrentBkgd() || !left || !right)
  {
    fprintf(stderr, "XMLLesson(): needed image not available\n");
  
    for (i = 0; i < num_scripts; i++)
    {
      SDL_FreeSurface(titles[i]);
      SDL_FreeSurface(select[i]);
      titles[i] = select[i] = NULL;
    }

    SDL_FreeSurface(left);
    SDL_FreeSurface(right);
    left = right = NULL;

    return 0;
  }


  leftRect.w = left->w;
  leftRect.h = left->h;
  leftRect.x = T4K_GetScreen()->w/2 - 80 - (leftRect.w/2);
  leftRect.y = T4K_GetScreen()->h - 50;

  rightRect.w = right->w; 
  rightRect.h = right->h;
  rightRect.x = T4K_GetScreen()->w/2 + 80 - (rightRect.w/2);
  rightRect.y = T4K_GetScreen()->h - 50;

  /* set initial rect sizes */
  titleRects[0].y = 30;
  titleRects[0].w = titleRects[0].h = titleRects[0].x = 0;

  for (i = 1; i < 8; i++)
  { 
    titleRects[i].y = titleRects[i - 1].y + 50;
    titleRects[i].w = titleRects[i].h = titleRects[i].x = 0;
  }

  /* Main event loop for this screen: */
  while (!stop)
  {
    while (SDL_PollEvent(&event))
    {
      if (HandleWindowResizeEvent(&event))
      {
        leftRect.x = T4K_GetScreen()->w/2 - 80 - (leftRect.w/2);
        leftRect.y = T4K_GetScreen()->h - 50;
        rightRect.x = T4K_GetScreen()->w/2 + 80 - (rightRect.w/2);
        rightRect.y = T4K_GetScreen()->h - 50;
        redraw = 1;
        continue;
      }
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
          return 0; /* Return control to the main program so we can exit cleanly */
          break;

        case SDL_EVENT_MOUSE_MOTION:
          for (i = 0; (i < 8) && (loc - (loc % 8) + i < num_scripts); i++)
            if (inRect(titleRects[i], event.motion.x, event.motion.y ))
            {
              loc = loc - (loc % 8) + i;
              break;
            }
          break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
          if (inRect( leftRect, event.button.x, event.button.y ))
          {
            if (loc - (loc % 8) - 8 >= 0)
            {
              loc = loc - (loc % 8) - 8;
              break;
            }
          }

          if (inRect(rightRect, event.button.x, event.button.y))
          {
            if (loc - (loc % 8) + 8 < num_scripts)
            {
              loc = loc - (loc % 8) + 8;
              break;
            }
          }

          for (i = 0; (i < 8) && (loc - (loc % 8) + i < num_scripts); i++)
          {
            if (inRect(titleRects[i], event.button.x, event.button.y))
            {
              loc = loc - (loc % 8) + i;

              /* If braille is not enabled or scripts_braille folder does not exist
               * then select the default path */

			  if(settings.use_english)
				snprintf(fn, sizeof(fn), "%s/scripts_braille/%s", settings.default_data_path, script_filenames[loc]);
			  else
				snprintf(fn, sizeof(fn), "%s/scripts_braille/%s", settings.theme_data_path, script_filenames[loc]);

              if(!settings.braille || !CheckFile(fn))
              {
				if(settings.use_english)
					snprintf(fn, sizeof(fn), "%s/scripts/%s", settings.default_data_path, script_filenames[loc]);
				else
					snprintf(fn, sizeof(fn), "%s/scripts/%s", settings.theme_data_path, script_filenames[loc]);
			  }
              stop = 1;
              break; 
            }
          }

          break;

        case SDL_EVENT_KEY_DOWN:
          if (event.key.key == SDLK_ESCAPE)
          {
            stop = 2;
            break;
          }

          if (event.key.key == SDLK_RETURN)
          {
              /* If braille is not enabled or scripts_braille folder does not exist
               * then select the default path */

			  if(settings.use_english)
				snprintf(fn, sizeof(fn), "%s/scripts_braille/%s", settings.default_data_path, script_filenames[loc]);
			  else
				snprintf(fn, sizeof(fn), "%s/scripts_braille/%s", settings.theme_data_path, script_filenames[loc]);

              if(!settings.braille || !CheckFile(fn))
              {
				if(settings.use_english)
					snprintf(fn, sizeof(fn), "%s/scripts/%s", settings.default_data_path, script_filenames[loc]);
				else
					snprintf(fn, sizeof(fn), "%s/scripts/%s", settings.theme_data_path, script_filenames[loc]);
			  }
			  stop = 1;
			  break;
          }

          if ((event.key.key == SDLK_LEFT)
           || (event.key.key == SDLK_PAGEUP))
          {
            if (loc - (loc % 8) - 8 >= 0)
              loc = loc - (loc % 8) - 8;
          }

          if ((event.key.key == SDLK_RIGHT)
           || (event.key.key == SDLK_PAGEDOWN))
          {
            if (loc - (loc % 8) + 8 < num_scripts)
              loc = (loc - (loc % 8) + 8);
          }

          if ((event.key.key == SDLK_UP)
	     ||
	      (event.key.key == SDLK_k))
          {
            if (loc > 0)
              loc--;
            else if (num_scripts > 0)
              loc = num_scripts - 1;
          }

          if ((event.key.key == SDLK_DOWN)
	     ||
	      (event.key.key == SDLK_j))
          {
            if (loc + 1 < num_scripts)
              loc++;
            else if (num_scripts > 0)
              loc = 0;
          }

          if (event.key.key == SDLK_TAB && num_scripts > 0)
          {
            if (event.key.mod & SDL_KMOD_SHIFT)
              loc = (loc > 0) ? (loc - 1) : (num_scripts - 1);
            else
              loc = (loc + 1 < num_scripts) ? (loc + 1) : 0;
          }

          if (event.key.key == SDLK_F5 && !event.key.repeat)
            ToggleTTS();

          if (event.key.key == SDLK_F9 && !event.key.repeat)
            ToggleBraille();
          if (event.key.key == SDLK_F10 && !event.key.repeat)
          {
            SwitchScreenMode();
            leftRect.x = T4K_GetScreen()->w/2 - 80 - (leftRect.w/2);
            leftRect.y = T4K_GetScreen()->h - 50;
            rightRect.x = T4K_GetScreen()->w/2 + 80 - (rightRect.w/2);
            rightRect.y = T4K_GetScreen()->h - 50;
            redraw = 1;
          }
      }
    }

    /* Redraw if we have changed location or resized: */
    if (old_loc != loc || redraw)
    {
      int start;

      SDL_BlitSurface(CurrentBkgd(), NULL, T4K_GetScreen(), NULL );

      start = loc - (loc % 8);

      for (i = start; i <  MIN(start + 8, num_scripts); i++) 
      {
        if (titles[i])
        {
          titleRects[i % 8].x = T4K_GetScreen()->w/2 - (titles[i]->w/2);
          titleRects[i % 8].w = titles[i]->w;
          titleRects[i % 8].h = titles[i]->h;
        }
        if (i == loc && select[loc])
        {   /* Draw selected text in yellow:  */
          SDL_BlitSurface(select[loc], NULL, T4K_GetScreen(), &titleRects[i%8]);
		  if (old_loc != loc)
		    T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,"%s",script_display_names[loc]);
        }
        else if (titles[i])
        {            /* Draw unselected text in white: */
          SDL_BlitSurface(titles[i], NULL, T4K_GetScreen(), &titleRects[i%8]);
	    }
      }

      /* --- draw arrow buttons --- */
      if (start > 0 && left)
        SDL_BlitSurface(left, NULL, T4K_GetScreen(), &leftRect);

      if (start + 8 < num_scripts && right)
        SDL_BlitSurface(right, NULL, T4K_GetScreen(), &rightRect);

      T4K_PresentScreen();
      redraw = 0;
    }

    SDL_Delay(40);
    old_loc = loc;
  }

  /* --- clear graphics before leaving function --- */ 
  for (i = 0; i < num_scripts; i++)
  {
    if (titles[i])
      SDL_FreeSurface(titles[i]);
    if (select[i])
      SDL_FreeSurface(select[i]);
    titles[i] = select[i] = NULL;
  }

  SDL_FreeSurface(left);
  SDL_FreeSurface(right);
  left = right = NULL; /* Maybe overkill - about to be destroyed anyway */

  FreeBothBkgds();


  if (stop == 2)
  {
    SDL_ShowCursor(1);
    return 0;
  }

  /* Getting to here means "stop == 1", try to run chosen script: */
  if (load_script(fn) != 0)
  {
    fprintf(stderr, "load_script() failed to load '%s'\n",fn);
    SDL_ShowCursor(1);
    return 0; // bail if any errors occur
  }

  DEBUGCODE { fprintf(stderr, "Attempting to run script: %s\n", fn); }

  run_script();
  SDL_ShowCursor(1);

  LOG("Leave XMLLesson()\n");

  return 1;
}



/************************************************************************/
/*                                                                      */ 
/*         "Private" functions (local to scripting.c)                   */
/*                                                                      */
/************************************************************************/


static char* get_quote(const char* in)
{
    int start, finish;
    char *out;

    if (!in) return NULL;

    for (start=0; start<strlen(in) && in[start] != '"'; start++);  // find the first "

    if (start >= strlen(in)) return 0; // return null string if no " found

    start++; // move past the "
    
    for (finish=start; finish<strlen(in) && in[finish] != '"'; finish++); // find the next "

    if (finish >= strlen(in)) return 0; // return null string if no " found
    
    out = malloc(finish - start + 2);
    if (!out) return NULL;
    
    snprintf(out, finish - start + 1, "%s", &in[start]);
    out[finish-start] = 0;
    
    return out;
}


static int get_int(const char* in)
{
    char *t = get_quote(in);
    int ans=-1;
    if (t) {
        ans = atoi(t);
        free(t);
    }
    return ans;
}


static char hex2int(char b, char s)
{
    char ans=0;
        
    if      ((b>='0') && (b<='9'))       ans=16*(b-'0');
    else if ((b>='A') && (b<='F'))       ans=16*(b-'A'+10);
    else if ((b>='a') && (b<='f'))       ans=16*(b-'a'+10);
    
    if      ((s>='0') && (s<='9'))       ans+=(s-'0');
    else if ((s>='A') && (s<='F'))       ans+=(s-'A'+10);
    else if ((s>='a') && (s<='f'))       ans+=(s-'a'+10);

    return ans;
}


static SDL_Color* get_color(const char* in)
{
    char* col;
    SDL_Color* out = calloc(1, sizeof(SDL_Color));
    if (!out)
        return NULL;
    col = get_quote(in);

    if (col && (strlen(col) == 7) && (col[0] == '#')) {
        out->r = hex2int( col[1], col[2] );
        out->g = hex2int( col[3], col[4] );
        out->b = hex2int( col[5], col[6] );
    }

    free(col);

    return out;
}

scriptType* curScript = NULL;
pageType* curPage = NULL;
itemType* curItem = NULL;

static int read_script_line(FILE* f, char* str, size_t size)
{
  while (fgets(str, (int)size, f) != NULL)
  {
    size_t sl = strlen(str);
    while (sl > 0 && (str[sl - 1] == '\n' || str[sl - 1] == '\r'))
      str[--sl] = '\0';

    size_t lead = 0;
    while (lead < sl && (str[lead] == ' ' || str[lead] == '\t' ||
                         str[lead] == '\v' || str[lead] == '\f'))
      lead++;
    if (lead > 0)
    {
      memmove(str, str + lead, sl - lead + 1);
      sl -= lead;
    }
    if (sl > 0)
      return 1;
  }
  return EOF;
}

static int load_script(const char* fn)
{
  int i;
  char str[4096];
  FILE* f = NULL;
    
  DEBUGCODE
  {
    fprintf(stderr, "\nEnter load_script() - attempt to load '%s'\n", fn);
  }

  if (curScript)
  {
    LOG( "previous script in memory, removing now!\n");
    close_script();
  }
    

  f = fopen(fn, "r");

  if (f == NULL)
  {
    fprintf(stderr, "error loading script %s\n", fn);
    return -1;
  }

  do
  {
    int fscanf_result = read_script_line(f, str, sizeof(str));
    if (fscanf_result == EOF)
      break;

    if (strncmp("<!--", str, 4) == 0)
    {
        /* -- comment section found, ignore everything until comment close -- */
        int found = 0;
        char* tmpStr;

        do
        {
            // search the current line for comment end
            for ( tmpStr = str; strlen(tmpStr) >= 3 && !found; tmpStr++ )
            {    
                 if (strncmp("-->",tmpStr, 3) == 0)
                 {
                     // move past the comment end tag
                     tmpStr += 2;
                     found = 1;
                 }
            }

            // if the comment end was not found get another line
            if (!found)
            {
                fscanf_result = read_script_line(f, str, sizeof(str));
                tmpStr = str;
            }

            // we did find the end of the comment
            else
            {
                while (*tmpStr == ' ' || *tmpStr == '\t')
                  tmpStr++;

                if (strlen(tmpStr) > 0)
                {
                    // copy the rest of the line into str for processing (overlapping safe)
                    size_t rlen = strlen(tmpStr);
                    memmove(str, tmpStr, rlen + 1);
                }
                else
                {
                    // str needs another line, this one is used up
                    fscanf_result = read_script_line(f, str, sizeof(str));
                    tmpStr = str;
                }
                
                // if the next line is a comment, start all over again
                if (fscanf_result != EOF && strncmp("<!--", str, 4) == 0)
                {
                    found = 0;
                }
            }

        } while ( fscanf_result != EOF && !found );
        
        /* -- if we reached the end of the file and saw no close to the comment, generate a warning -- */
        if ( !found && fscanf_result == EOF )
        {
            fprintf(stderr, "XML Warning: End of file reached looking for the end of a comment.\n");
            break;
        }

        /* -- don't continue processing if at EOF -- */
        if (fscanf_result == EOF)
        {
            break;
        }
    }

    if (strncmp("<script", str, 7) == 0)
    {
      /* -- allocate space for the lesson info -- */
      curScript = (scriptType*)calloc(1, sizeof(scriptType));
      for (i = 7; i < strlen(str) && str[i] != '>'; i++) 
      {
        if ((str[i] == 't') && strncmp("title", &str[i], 5) == 0)
          curScript->title = get_quote(&str[i + 5]);

        if ((str[i]=='b') && strncmp("bgcolor", &str[i], 7) == 0)
          curScript->bgcolor = get_color(&str[i + 7]);

        if ((str[i]=='b') && strncmp("background", &str[i], 10) == 0)
          curScript->background = get_quote(&str[i + 10]);

        if ((str[i]=='f') && strncmp("fgcolor", &str[i], 7) == 0) 
          curScript->fgcolor = get_color(&str[i + 7]); 
      }
    }
    else if (strncmp("<page", str,  5)==0)
    {
      if (curScript==NULL)
      {
        fprintf(stderr, "CRITICAL XML ERROR: <page> should be in a <script> in file %s line (todo)", fn);
        fclose(f);
        close_script();
        return -1;
      }

      if (curScript->pages==NULL)
      {
        curPage = (pageType *)calloc(1,sizeof(pageType));
        curPage->prev = curPage;
        curScript->pages = curPage; 
      }
      else
      {
        curPage->next = (pageType*)calloc(1, sizeof(pageType));
        curPage->next->prev = curPage;
        curPage = curPage->next;
      }

      for (i = 5; i < strlen(str) && str[i]!='>'; i++)
      {
        if ((str[i] == 'b') && strncmp("background", &str[i], 10) == 0) 
          curPage->background = get_quote(&str[i + 10]);

        if ((str[i]== 't') && strncmp("title", &str[i], 5) == 0) 
          curPage->title = get_quote(&str[i + 5]);

        if ((str[i] == 'b') && strncmp("bgcolor", &str[i], 7) == 0) 
          curPage->bgcolor = get_color(&str[i + 7]);

        if ((str[i] == 'f') && strncmp("fgcolor", &str[i], 7) == 0) 
          curPage->fgcolor = get_color(&str[i + 7]);
      }
    }
    else if (strncmp("<text", str,  5) == 0)
    {
      if (curPage == NULL)
      {
        fprintf(stderr, "CRITICAL XML ERROR: <text> should be in a <page> in file %s line (todo)", fn);
        fclose(f);
        close_script();
        return -1;
      }

      if (curPage->items == NULL) 
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      }
      else
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemTEXT;
      curItem->x = curItem->y = -1;

      for (i = 5; i<strlen(str) && str[i]!='>'; i++)
      {
        if ((str[i] == 's') && strncmp("size", &str[i], 4) == 0)
          curItem->size = (char)get_int(&str[i + 4]);

        if ((str[i] == 'a') && strncmp("align", &str[i], 5) == 0)
        {
          char* t = get_quote(&str[i+5]);

          if (t && strlen(t)>=1)
          {
            if ((t[0] == 'l') || (t[0]=='L'))
              curItem->align='l';	// left
            if ((t[0] == 'c') || (t[0]=='C'))
              curItem->align='c';	// center
            if ((t[0] == 'r') || (t[0]=='R'))
              curItem->align='r';	// right
            if ((t[0] == 'm') || (t[0]=='M'))
              curItem->align='c';	// let 'm'iddle work as "center"
          }
          free(t);
        }

        if ((str[i] == 'c') && strncmp("color", &str[i], 5) == 0)
           curItem->color = get_color(&str[i + 5]);

        if ((str[i]== 'x') && strncmp(" x=", &str[i - 1], 3) == 0)
           curItem->x = get_int(&str[i + 2]);

        if ((str[i] == 'y') && strncmp(" y=", &str[i - 1], 3) == 0)
           curItem->y = get_int(&str[i + 2]);
      }

      /* --- grab the text between <text> and </text> --- */
      {
        int start, finish;
        int slen = (int)strlen(str);

        if (slen > 5)
        {
          for (start = 5; start < slen - 5 && str[start] != '>'; start++);

          start++; // advance passed the '>'

          for (finish = slen - 6; finish > 5; finish--)
             if (strncmp( "</text>", &str[finish], 7) == 0)
               break;

          finish--; // advance passed the '<'

          if (start <= finish)
          {
            curItem->data = (char*)calloc(1, finish - start + 2);
            if (curItem->data)
              strncpy(curItem->data, &str[start], finish - start + 1);
          }
          else
          {
            if (start == finish + 1)
            {
              curItem->data = (char*)calloc(1, 2);
              if (curItem->data)
                curItem->data[0]=' ';
            }
          }
        }
      }

    } 
    else if (strncmp("<img", str, 4) == 0)
    {
      if (curPage == NULL)
      {
        fprintf(stderr,
                "CRITICAL XML ERROR: <img> should be in a <page> in file %s line (todo)",
               fn);
        fclose(f);
        close_script();
        return -1; //Return control to the main program for a clean exit
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      }
      else 
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemIMG;
      curItem->x = curItem->y = -1;

      for (i = 5; i < strlen(str); i++) 
      {
        if ((str[i] == 'o') && strncmp("onclickplay", &str[i], 11) == 0)
          curItem->onclick = get_quote(&str[i + 3]);

        if ((str[i] == 'x') && strncmp(" x=", &str[i - 1], 3) == 0)
          curItem->x = get_int(&str[i + 2]);

        if ((str[i] == 'y') && strncmp(" y=", &str[i - 1], 3) == 0)
          curItem->y = get_int(&str[i + 2]);

        if ((str[i] == 's') && strncmp("src", &str[i], 3) == 0)
          curItem->data = get_quote(&str[i + 3]);

        if ((str[i] == 'a') && strncmp("align", &str[i], 5) == 0)
        {
          char* t = get_quote(&str[i + 5]);

          if (t && strlen(t) >= 1)
          {
            if ((t[0] == 'l') || (t[0] == 'L'))
               curItem->align='l';	// left

            if ((t[0] == 'c') || (t[0]=='C'))
               curItem->align='c';	// center

            if ((t[0] == 'r') || (t[0]=='R'))
               curItem->align='r';	// right

            if ((t[0] == 'm') || (t[0]=='M'))
               curItem->align='c';	// let 'm'iddle work as "center"
          }
          free(t);
        }
      }
    }
    else if (strncmp("<bkgd", str, 5) == 0)
    {
      if (curPage == NULL)
      {
        fprintf(stderr,
                "CRITICAL XML ERROR: <bkgd> should be in a <page> in file %s line (todo)",
               fn);
        fclose(f);
        close_script();
        return -1; //Return control to the main program for a clean exit
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      }
      else 
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemBKGD;
      curItem->x = curItem->y = -1;


      for (i = 6; i < strlen(str); i++) 
      {
        if ((str[i] == 's') && strncmp("src", &str[i], 3) == 0)
          curItem->data = get_quote(&str[i + 3]);
      }
    }

    else if (strncmp("<wav", str, 4) == 0)
    {
      if (curPage == NULL)
      { 
        fprintf(stderr,
                "CRITICAL XML ERROR: <wav> should be in a <page> in file %s line (todo)",
                fn);
        fclose(f);
        close_script();
        return -1;  /* Return control to main program for a clean exit */
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      } 
      else 
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemWAV;
      curItem->loop = 0;

      for (i =5 ; i < strlen(str); i++)
      {
        if ((str[i] == 's') && strncmp("src", &str[i], 3) ==0 )
          curItem->data = get_quote(&str[i + 3]);

        if ((str[i] == 'l') && strncmp("loop", &str[i], 4) == 0)
        {
          char* t = get_quote(&str[i + 4]);

          if (t && strlen(t) >= 1)
          {
            if ((t[0] == 't') || (t[0]=='T'))
              curItem->loop = 1;
          } 
          free(t);
        }
      }
    }
    else if (strncmp("<prac", str, 5) == 0)
    {
      if (curPage == NULL)
      {
        fprintf(stderr,
                "CRITICAL XML ERROR: <prac> should be in a <page> in file %s line (todo)",

                fn);
        fclose(f);
        close_script();
        return -1; /* Return control to the main program for a clean exit */
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      }
      else
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemPRAC;

      for (i = 5; i < strlen(str) && str[i] != '>'; i++)
      {
        if ((str[i] == 's') && strncmp("size", &str[i], 4) == 0) 
          curItem->size = (char)get_int( &str[i + 4]);

        if ((str[i] == 'g') && strncmp("goal", &str[i], 4) == 0) 
          curItem->goal = (char)get_int(&str[i + 4]);

        if ((str[i] == 'a') && strncmp("align", &str[i], 5) == 0)
        {
          char* t = get_quote(&str[i + 5]);

          if (t && strlen(t) >= 1)
          {
            if ((t[0] == 'l') || (t[0]=='L'))
              curItem->align = 'l';	// left
            if ((t[0] == 'c') || (t[0]=='C'))
              curItem->align = 'c';	// center
            if ((t[0] == 'r') || (t[0]=='R'))
              curItem->align = 'r';	// right
            if ((t[0] == 'm') || (t[0]=='M'))
              curItem->align = 'c';	// let 'm'iddle work as "center"
          }
                   free(t);
        }

        if ((str[i] == 'c') && strncmp("color", &str[i], 5) == 0)
          curItem->color = get_color(&str[i + 5]);
      }

      { /* --- grab the text between <prac> and </prac> --- */
        int start, finish;
        int slen = (int)strlen(str);

        if (slen > 5)
        {
          for (start = 5; start < slen - 5 && str[start] != '>'; start++);

          start++; // advance passed the '>/* --- grab the text between <prac> and </prac> --- */'

          for (finish = slen - 6; finish > 5; finish--)
            if (strncmp("</prac>", &str[finish], 7) == 0)
              break;

          finish--; // advance passed the '<'

          if (start <= finish)
          {
            curItem->data = (char*)calloc(1, finish - start + 2);
            if (curItem->data)
              strncpy(curItem->data, &str[start], finish - start + 1);
          }
          else
          {
            if (start == finish + 1)
            {
              curItem->data = (char*)calloc(1, 2);
              if (curItem->data)
                curItem->data[0]=' ';
            }
          }
        }
      }
    }
    else if (strncmp("<waitforinput", str, 13) == 0)
    { 
      if (curPage == NULL)
      {
        fprintf(stderr,
               "CRITICAL XML ERROR: <waitforinput> should be in a <page> in file %s line (todo)",
                fn);
        fclose(f);
        close_script();
        return -1;
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      } 
      else
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemWFIN;

    }
    else if (strncmp("<waitforchar",  str, 12) == 0)
    { 
      if (curPage == NULL)
      {
        fprintf(stderr,
               "CRITICAL XML ERROR: <waitforchar> should be in a <page> in file %s line (todo)",
               fn);
        fclose(f);
        close_script();
        return -1;
      }

      if (curPage->items == NULL)
      {
        curItem = (itemType*)calloc(1, sizeof(itemType));
        curPage->items = curItem;
      }
      else
      {
        curItem->next = (itemType*)calloc(1, sizeof(itemType));
        curItem = curItem->next;
      }

      curItem->type = itemWFCH;
    }
    else if (strncmp("</",str, 2) == 0)
    {
      /* do nothing */
    }
    else
      fprintf(stderr, "not recognized: %s\n", str); 

  } while(!feof(f));

  fclose(f);

  LOG("Leave load_script()\n");

  return 0;
}




static SDL_Rect script_canvas_dest_rect(SDL_Surface* scr)
{
  SDL_Rect dst = {0, 0, RES_X, RES_Y};
  if (!scr || scr->w <= 0 || scr->h <= 0)
    return dst;

  float sx = (float)scr->w / (float)RES_X;
  float sy = (float)scr->h / (float)RES_Y;
  float s = (sx < sy) ? sx : sy;
  if (s <= 0.0f)
    s = 1.0f;

  dst.w = (int)(RES_X * s + 0.5f);
  dst.h = (int)(RES_Y * s + 0.5f);
  if (dst.w > scr->w) dst.w = scr->w;
  if (dst.h > scr->h) dst.h = scr->h;
  dst.x = (scr->w - dst.w) / 2;
  dst.y = (scr->h - dst.h) / 2;
  return dst;
}

static void present_script_canvas(SDL_Surface* canvas, SDL_Surface* full_bkg, SDL_Color* fill_col)
{
  SDL_Surface* scr = T4K_GetScreen();
  SDL_Rect dst;

  if (!canvas || !scr)
    return;

  dst = script_canvas_dest_rect(scr);
  if (full_bkg)
  {
    SDL_SetSurfaceBlendMode(full_bkg, SDL_BLENDMODE_NONE);
    if (full_bkg->w == scr->w && full_bkg->h == scr->h)
      SDL_BlitSurface(full_bkg, NULL, scr, NULL);
    else
      SDL_BlitSurfaceScaled(full_bkg, NULL, scr, NULL, SDL_SCALEMODE_LINEAR);
  }
  else
  {
    Uint32 bg = fill_col
                ? SDL_MapSurfaceRGB(scr, fill_col->r, fill_col->g, fill_col->b)
                : SDL_MapSurfaceRGB(scr, 0, 24, 64);
    SDL_FillRect(scr, NULL, bg);
  }

  SDL_SetSurfaceBlendMode(canvas, SDL_BLENDMODE_BLEND);
  if (dst.w == canvas->w && dst.h == canvas->h)
    SDL_BlitSurface(canvas, NULL, scr, &dst);
  else
    SDL_BlitSurfaceScaled(canvas, NULL, scr, &dst, SDL_SCALEMODE_LINEAR);
  T4K_PresentScreen();
}

static void run_script(void)
{
  const size_t tts_buf_cap = 65536;
  /* Used to announce the Lesson instruction */
  char *tts_buffer;
  SDL_Surface* canvas = NULL;
  SDL_Surface* full_bkg = NULL;
  tts_buffer = malloc(tts_buf_cap);
  if (tts_buffer)
    tts_buffer[0] = '\0';
	
  /* FIXME FNLEN doesn't make sense for size of these arrays */
  Mix_Chunk* sounds[FNLEN] = {NULL};

  /* --- for on mouse click on an image --- */
  Mix_Chunk* clickWavs[FNLEN] = {NULL};
  SDL_Rect   clickRects[FNLEN];

  LOG("\nEnter run_script()\n");

  if (!curScript || !T4K_GetScreen())
  {
    fprintf(stderr, "run_script() - Error: curScript or screen is NULL\n");
    if (tts_buffer)
      free(tts_buffer);
    return;
  }

  /* Render XML script items onto their authored 640x480 transparent canvas and
     composite over a full-bleed background so widescreen windows fill edge to
     edge with zero black sidebars, zero stale menus, and zero stretched art. */
  canvas = SDL_CreateSurface(RES_X, RES_Y, SDL_PIXELFORMAT_RGBA32);
  if (!canvas)
  {
    if (tts_buffer)
      free(tts_buffer);
    return;
  }
  SDL_SetSurfaceBlendMode(canvas, SDL_BLENDMODE_BLEND);
  SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, 0, 0, 0, 0));

  /* Default full-bleed backdrop when script has no explicit bgcolor */
  if (!curScript->bgcolor)
    full_bkg = LoadImage("main_bkg.png", IMG_REGULAR | IMG_NOT_REQUIRED);

  curPage = curScript->pages;
  int nav_dir = 1;

  while (curPage)
  {
    int y = 0;
    int skip = 0;
    int numWavs = 0;
    int numClicks = 0;
    SDL_Color* page_fill = curPage->bgcolor ? curPage->bgcolor : curScript->bgcolor;
    
    curItem = curPage->items;

    /* Skip empty pages (e.g. legacy spacer <page></page> elements) in the
     * current navigation direction instead of spinning forever. */
    if (!curItem)
    {
      curPage = (nav_dir < 0) ? curPage->prev : curPage->next;
      continue;
    }
    nav_dir = 1;

    /* --- setup background color (always clear previous page contents) --- */
    if (page_fill)
      SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, page_fill->r, page_fill->g, page_fill->b, 255));
    else
      SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, 0, 0, 0, 0));

    /* --- setup background image --- */
    if (curPage->background)
    {
      SDL_Surface* img = LoadImage(curPage->background, IMG_REGULAR|IMG_NOT_REQUIRED);
      if (img)
      {
        if (full_bkg) SDL_FreeSurface(full_bkg);
        full_bkg = img;
        SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, 0, 0, 0, 0));
      }
    }
    else if (curScript->background)
    {
      SDL_Surface* img = LoadImage(curScript->background, IMG_REGULAR|IMG_NOT_REQUIRED);
      if (img)
      {
        if (full_bkg) SDL_FreeSurface(full_bkg);
        full_bkg = img;
        SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, 0, 0, 0, 0));
      }
    }

    /* --- go through all the items in the page --- */
    while (curItem)
    {
      switch (curItem->type)
      {
        case itemIMG:
        {
          SDL_Surface* img = LoadImage(curItem->data, IMG_ALPHA|IMG_NOT_REQUIRED);
          if (img)
          {
            /* --- figure out where to put it! --- */
            SDL_Rect loc;
            loc.w = img->w;
            loc.h = img->h;

            /* --- if user specifies y location, use it --- */
            if (curItem->y >= 0)
            {
              loc.y = curItem->y;
            }
            else
            {
              loc.y = y;
              y += loc.h;
            }

            /* --- if user specifies x location, use it --- */
            if (curItem->x >= 0)
            {
              loc.x = curItem->x;
            }
            else
            {
              switch (curItem->align)
              {
                case 'r':
                  loc.x = canvas->w - loc.w;
                  break;
                case 'c':
                  loc.x = (canvas->w - loc.w)/2;
                  break;
                default:
                  loc.x = 0;
                  break;
              }
            }

            /* --- and blit! --- */
            SDL_BlitSurface(img, NULL, canvas, &loc);

            /* --- does it do click and play --- */
            if (curItem->onclick && numClicks < FNLEN)
            {
              if (settings.sys_sound)
                clickWavs[numClicks] = LoadSound(curItem->onclick);
              clickRects[numClicks].x = loc.x;
              clickRects[numClicks].y = loc.y;
              clickRects[numClicks].w = loc.w;
              clickRects[numClicks].h = loc.h;
              numClicks++;
            }

            SDL_FreeSurface(img);
          }
          break;
        }

        case itemBKGD:
        {
          SDL_Surface* img = LoadImage(curItem->data, IMG_REGULAR|IMG_NOT_REQUIRED);
          if (img)
          {
            if (full_bkg) SDL_FreeSurface(full_bkg);
            full_bkg = img;
            SDL_FillRect(canvas, NULL, SDL_MapSurfaceRGBA(canvas, 0, 0, 0, 0));
          }
          break;
        }

        case itemTEXT:
        {
          const char* text_str;
          if (!curItem->data)
            break;

          text_str = curItem->data;
          {
            int has_nonspace = 0;
            const char* p;
            for (p = text_str; *p != '\0'; p++)
            {
              if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
              {
                has_nonspace = 1;
                break;
              }
            }
            if (has_nonspace)
            {
              const char* tr = _(text_str);
              if (tr && strncmp(tr, "Project-Id-Version", 18) != 0)
                text_str = tr;
            }
          }

          /* Append each text line's to the lesson instruction */
          if (tts_buffer)
          {
            size_t cur_len = strlen(tts_buffer);
            if (cur_len + 1 < tts_buf_cap)
              strncat(tts_buffer, text_str, tts_buf_cap - cur_len - 1);
          }
	
          SDL_Surface* img;
          SDL_Color* col;

          int shown, toshow; // used to wrap text
          char tmp[FNLEN];   // used to hold temp text for wrapping

           /* Sanity check - use default font size if size not specified: */
          if ((curItem->size < 8) || (curItem->size > 80))
            curItem->size = DEFAULT_SCRIPT_FONT_SIZE; //currently 24

          if (curItem->color)
            col = curItem->color;
          else if (curPage->fgcolor)
            col = curPage->fgcolor;
          else if (curScript->fgcolor)
            col = curScript->fgcolor;
          else 
            col = (SDL_Color*)&white;

          shown = 0;


          do 
          {
            if ((shown > 0) && (text_str[shown] == ' '))
              shown++;
            {
              size_t rem = strlen(&text_str[shown]);
              int lo = 1, hi, best = 0;

              if (rem >= FNLEN)
                rem = FNLEN - 1;
              hi = (int)rem;
              while (hi > 0 && ((unsigned char)text_str[shown + hi] & 0xC0) == 0x80)
                hi--;

              /* Fast check: full remaining line fits */
              if (hi > 0)
              {
                memcpy(tmp, &text_str[shown], (size_t)hi);
                tmp[hi] = '\0';
                img = SimpleText(tmp, (int)curItem->size, col);
                if (img && img->w + 20 < canvas->w)
                {
                  best = hi;
                }
                if (img) { SDL_FreeSurface(img); img = NULL; }
              }

              /* Binary search UTF-8-safe prefix when wrapping is needed */
              if (best == 0 && hi > 0)
              {
                while (lo <= hi)
                {
                  int mid = lo + (hi - lo) / 2;
                  while (mid > lo && ((unsigned char)text_str[shown + mid] & 0xC0) == 0x80)
                    mid--;
                  memcpy(tmp, &text_str[shown], (size_t)mid);
                  tmp[mid] = '\0';
                  img = SimpleText(tmp, (int)curItem->size, col);
                  if (img && img->w + 20 < canvas->w)
                  {
                    best = mid;
                    lo = mid + 1;
                    while (lo <= hi && ((unsigned char)text_str[shown + lo] & 0xC0) == 0x80)
                      lo++;
                  }
                  else
                  {
                    hi = mid - 1;
                  }
                  if (img) { SDL_FreeSurface(img); img = NULL; }
                }
                if (best == 0)
                {
                  best = 1;
                  while (best < (int)rem && ((unsigned char)text_str[shown + best] & 0xC0) == 0x80)
                    best++;
                }
              }

              toshow = best;
              memcpy(tmp, &text_str[shown], (size_t)toshow);
              tmp[toshow] = '\0';
            }

            shown += toshow;

            img = SimpleText(tmp, (int)curItem->size, col);

            if (img)
            {
              SDL_Rect loc;
              /* --- figure out where to put it! --- */
              loc.w = img->w;
              loc.h = img->h;

              /* --- if user specifies y location, use it --- */
              if (curItem->y >= 0)
                loc.y = curItem->y;
              else
              {
                loc.y = y;
                y += loc.h;
              }

              /* --- if user specifies x location, use it --- */
              if (curItem->x >= 0)
                loc.x = curItem->x;
              else 
              {
                switch (curItem->align)
                {
                  case 'r':
                    loc.x = canvas->w - loc.w;
                    break;
                  case 'c':
                    loc.x = (canvas->w - loc.w)/2;
                    break;
                  default:
                    loc.x = 0;
                  break;
                }
              }

              /* --- and blit! --- */
              SDL_BlitSurface(img, NULL, canvas, &loc);
              SDL_FreeSurface(img);
            }
                    
          } while (shown < (int)strlen(text_str));
          

          break;

          
        }
        


        case itemWAV:
        {
          // HACK, we need to make sure no more than 8 sounds or so..
          if (numWavs < FNLEN)
          {
            sounds[numWavs] = LoadSound( curItem->data );

            // let audio.c handle calls to SDL_mixer
            //Mix_PlayChannel( numWavs, sounds[numWavs], -curItem->loop );
            PlaySoundLoop( sounds[numWavs], -curItem->loop );
            numWavs++;
          }
          break;
        }


        case itemWFIN:
        {

          int done = 0;

          // Make sure everything is on screen 
          present_script_canvas(canvas, full_bkg, page_fill);
          
          /* Announce the lesson instruction */
          if (tts_buffer)
          {
            T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,"%s",tts_buffer);
            tts_buffer[0] = '\0';
          }

          while (!done)
          {
            SDL_Delay(16);

            while (SDL_PollEvent(&event))
            {
              if (HandleWindowResizeEvent(&event))
              {
                present_script_canvas(canvas, full_bkg, page_fill);
                continue;
              }
              switch (event.type)
              {
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                {
                  int j;
                  SDL_Rect dst = script_canvas_dest_rect(T4K_GetScreen());
                  int cx = (dst.w > 0) ? (int)((event.button.x - dst.x) * (float)RES_X / dst.w) : (int)event.button.x;
                  int cy = (dst.h > 0) ? (int)((event.button.y - dst.y) * (float)RES_Y / dst.h) : (int)event.button.y;

                  for (j=0; j<numClicks; j++) 
                  {
                    if (inRect(clickRects[j], cx, cy))
                     PlaySound( clickWavs[j] );
                     // let audio.c handle calls to SDL_mixer
                     //Mix_PlayChannel(numWavs + j, clickWavs[j], 0);
                  }
                  break;
                }

                case SDL_EVENT_QUIT:
                {
                  curPage = NULL;
                  done = 1;
                  break;
                }

                case SDL_EVENT_KEY_DOWN: 
                {
                  switch (event.key.key)
                  {
                    case SDLK_ESCAPE: 
                      curPage = NULL;
                      done = 1;
                      break;  // quit
                    case SDLK_LEFT: 
                      curPage = curPage->prev;
                      nav_dir = -1;
                      skip = 1;
                      done = 1;
                      break;
                    case SDLK_RIGHT:
                    case SDLK_SPACE:
                    case SDLK_RETURN:
                      curPage = curPage->next;
                      skip = 1;
                      done = 1;
                      break;
                    case SDLK_F5:
                      if (!event.key.repeat)
                        ToggleTTS();
                      break;
                    case SDLK_F9:
                      if (!event.key.repeat)
                        ToggleBraille();
                      break;
                    case SDLK_F10:
                      if (!event.key.repeat)
                      {
                        SwitchScreenMode();
                        present_script_canvas(canvas, full_bkg, page_fill);
                      }
                      break;
                    default:
                      break;
                  };

                  break;
                }
              }
            }
          }
        }
        break;


        case itemWFCH:
        {
			
          int done = 0;
          
          /* Announce the lesson instruction */
          if (tts_buffer)
          {
            T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,"%s",tts_buffer);
            tts_buffer[0] = '\0';
          }
          
          
          // Make sure everything is on screen 
          present_script_canvas(canvas, full_bkg, page_fill);
          
          

          while (!done)
          {
            SDL_Delay(16);
            while (SDL_PollEvent(&event))
            {
              if (HandleWindowResizeEvent(&event))
              {
                present_script_canvas(canvas, full_bkg, page_fill);
                continue;
              }
              switch (event.type)
              {
                case SDL_EVENT_QUIT:
                {
                  curPage = NULL;
                  done = 1;
                  break;
                }

                case SDL_EVENT_KEY_DOWN: 
                {
                  switch (event.key.key)
                  {
                    case SDLK_ESCAPE: 
                    {
                      curPage = NULL;
                      done = 1;
                      break;  // quit
                    }
                    case SDLK_F5:
                      if (!event.key.repeat)
                        ToggleTTS();
                      break;
                    case SDLK_F9:
                      if (!event.key.repeat)
                        ToggleBraille();
                      break;
                    case SDLK_F10:
                      if (!event.key.repeat)
                      {
                        SwitchScreenMode();
                        present_script_canvas(canvas, full_bkg, page_fill);
                      }
                      break;
                    case SDLK_p:
                    case SDLK_SPACE:
                    {
                      if (!curItem->next)
                      {
                        curPage = curPage->next;
                        skip = 1;
                      }
                      done = 1;
                      break;
                    }
                    default:
                      if (event.key.scancode == SDL_SCANCODE_P)
                      {
                        if (!curItem->next)
                        {
                          curPage = curPage->next;
                          skip = 1;
                        }
                        done = 1;
                      }
                      break;
                  };
                  break;
                }
              }
            }
          }
        }
        break;

        case itemPRAC:
        {
          wchar_t wide_buf[FNLEN];
          if (curItem->data)
          {
            ConvertFromUTF8(wide_buf, curItem->data, FNLEN);
            if (Phrases(wide_buf) == 1)
            {
              curPage = NULL;
            }
          }
          break;
        }

        default:
        {
          /* do nothing */
        }
      }

      if (curPage == NULL || skip)
        break;

      if (curItem->next == NULL && curPage != NULL)
      {
        curPage = curPage->next;
        break;
      }
      else
        curItem = curItem->next;
    }
    
    
    present_script_canvas(canvas, full_bkg, page_fill);
    SDL_Delay(30);
        
        
    /* --- cleanup memory --- changing pages --- */
    { 
      int i;

      if (settings.sys_sound)
      {
        // halt all the channels before we try to free the sounds
        audioHaltChannel(-1);

        for (i=0; i<numWavs; i++)
        {
          // let audio.c handle calls to SDL_mixer
          //Mix_HaltChannel(i);

          Mix_FreeChunk(sounds[i]);
        }

        for (i = 0; i < numClicks; i++)
        {
          // let audio.c handle calls to SDL_mixer
          //Mix_HaltChannel(i + numWavs);

          Mix_FreeChunk(clickWavs[i]);
        }
      }
    }

  } /* --- End of "while (curPage)" loop ----*/

  if (full_bkg)
    SDL_FreeSurface(full_bkg);
  if (canvas)
    SDL_FreeSurface(canvas);
  if (tts_buffer)
    free(tts_buffer);

  LOG("Leave run_script()\n");
}


static void clear_items(itemType* i)
{
    itemType* n;

    /* if i is null, will return harmlessly: */
    while (i) {
        n = i->next;  // remember the next guy

        /* -- remove any data we are pointing to -- */
        free(i->data);
        free(i->onclick);
        free(i->color);

        /* -- remove ourselves --*/
        free(i);

        /* -- on to the next guy! -- */
        i = n;
    }
}

static void clear_pages(pageType* p)
{
    pageType* n;

    /* if p is null, will return harmlessly: */
    while (p) {
        n = p->next;  // remember the next guy

        /* -- remove all of our sub elements -- */
        clear_items(p->items);

        /* -- free anything we are pointing to --- */
        free(p->background);
        free(p->title);
        free(p->bgcolor);
        free(p->fgcolor);

        /* -- free ourselves -- */
        free(p);

        /* -- on to the next --*/
        p = n;
    }
}


static void close_script(void)
{
  if (curScript)
  {
    /* -- remove all the pages we have --*/
    clear_pages(curScript->pages);

    /* -- remove attributes we are pointing to -- */
    free(curScript->title);
    free(curScript->bgcolor);
    free(curScript->fgcolor);
    free(curScript->background);

    /* -- free yourself -- */
    free(curScript); 

    /* -- and remember you did -- */
    curScript = NULL;
  }
  curPage = NULL;
  curItem = NULL;
}


static void format_lesson_display_name(const char* filename, char* out, size_t out_size)
{
  char stem[FNLEN];
  size_t len;
  static const char* const numbered_prefixes[] = {
    "basic_lesson_",
    "lesson_",
    "leccion_basica_",
    "basis_lektion_",
    "lleicion_basica_",
    "ypok_",
    NULL
  };

  if (!out || out_size == 0)
    return;
  out[0] = '\0';
  if (!filename || filename[0] == '\0')
    return;

  snprintf(stem, sizeof(stem), "%s", filename);
  len = strlen(stem);
  if (len >= 4 && strncasecmp(stem + len - 4, ".xml", 4) == 0)
    stem[len - 4] = '\0';

  /* Check known numbered lesson prefixes or pure numeric names (e.g. 0.xml, Lesson_01.xml) */
  {
    const char* digits = NULL;
    int p_idx;
    for (p_idx = 0; numbered_prefixes[p_idx] != NULL; p_idx++)
    {
      size_t plen = strlen(numbered_prefixes[p_idx]);
      if (strncasecmp(stem, numbered_prefixes[p_idx], plen) == 0)
      {
        digits = stem + plen;
        break;
      }
    }
    if (!digits && stem[0] != '\0')
      digits = stem;

    if (digits && digits[0] != '\0')
    {
      int all_digits = 1;
      const char* d;
      for (d = digits; *d != '\0'; d++)
      {
        if (*d < '0' || *d > '9')
        {
          all_digits = 0;
          break;
        }
      }
      if (all_digits)
      {
        long num = strtol(digits, NULL, 10);
        const char* fmt = _("Lesson %d");
        const char* marker = strstr(fmt, "%d");
        if (marker && strchr(fmt, '%') == marker && strchr(marker + 2, '%') == NULL)
        {
          size_t pre = (size_t)(marker - fmt);
          snprintf(out, out_size, "%.*s%ld%s", (int)pre, fmt, num, marker + 2);
        }
        else
        {
          snprintf(out, out_size, "Lesson %ld", num);
        }
        return;
      }
    }
  }

  /* Fallback for descriptive filenames (e.g. les_jours_de_la_semaine.xml -> Les Jours De La Semaine) */
  {
    size_t src = 0, dst = 0;
    int cap_next = 1;
    while (stem[src] != '\0' && dst + 1 < out_size)
    {
      unsigned char ch = (unsigned char)stem[src++];
      if (ch == '_' || ch == '-' || ch == ' ')
      {
        if (dst > 0 && out[dst - 1] != ' ')
          out[dst++] = ' ';
        cap_next = 1;
      }
      else
      {
        out[dst++] = cap_next ? (char)toupper(ch) : (char)ch;
        cap_next = 0;
      }
    }
    while (dst > 0 && out[dst - 1] == ' ')
      dst--;
    out[dst] = '\0';
  }
}


static int is_xml_file(const struct dirent* xml_dirent)
{
  if (!xml_dirent)
    return 0;
  size_t len = strlen(xml_dirent->d_name);
  if (len < 4)
    return 0;
  const char* ending = &xml_dirent->d_name[len - 4]; 
  return (0 == strncasecmp(ending, ".xml", 4));
}

