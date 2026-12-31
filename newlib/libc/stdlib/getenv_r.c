/*
FUNCTION
<<_getenv_r>>---look up environment variable

INDEX
	_getenv_r
INDEX
	environ

SYNOPSIS
	#include <stdlib.h>
	char *_getenv_r(struct _reent *<[reent_ptr]>, const char *<[name]>);

DESCRIPTION
<<_getenv_r>> searches the list of environment variable names and values
(using the global pointer ``<<char **environ>>'') for a variable whose
name matches the string at <[name]>.  If a variable name matches,
<<_getenv_r>> returns a pointer to the associated value.

RETURNS
A pointer to the (string) value of the environment variable, or
<<NULL>> if there is no such environment variable.

PORTABILITY
<<_getenv_r>> is not ANSI; the rules for properly forming names of environment
variables vary from one system to another.  This implementation does not
permit '=' to be in identifiers.

<<_getenv_r>> requires a global pointer <<environ>>.
*/

/* This file may have been modified by DJ Delorie (Jan 1991).  If so,
** these modifications are Copyright (C) 1991 DJ Delorie.
*/

/*
 * Copyright (c) 1987 Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms are permitted
 * provided that: (1) source distributions retain this entire copyright
 * notice and comment, and (2) distributions including binaries display
 * the following acknowledgement:  ``This product includes software
 * developed by the University of California, Berkeley and its contributors''
 * in the documentation or other materials provided with the distribution.
 * Neither the name of the University nor the names of its
 * contributors may be used to endorse or promote products derived
 * from this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED ``AS IS'' AND WITHOUT ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
 */

#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include "envlock.h"

#ifdef __WARPOS__
#pragma pack(push,2)
#include <dos/dos.h>
#include <dos/var.h>
#include <proto/dos.h>
#pragma pack(pop)
#include <limits.h>

/* DOS variables can change outside libc.  Read them afresh but retain
   storage for each name so another getenv does not invalidate its value.  */
struct env_value
{
  struct env_value *next;
  char *value;
  size_t size;
  char name[];
};

static struct env_value *env_values;

static void
free_env_values (void)
{
  while (env_values)
    {
      struct env_value *entry = env_values;
      env_values = entry->next;
      free (entry->value);
      free (entry);
    }
}

/* Run before the WarpOS malloc pool is released at priority 110.  */
static void *const fini_env[2] __attribute__ ((section (".fini"), used))
  = { (void *) free_env_values, (void *) 120 };
#else
extern char **environ;

/* Only deal with a pointer to environ, to work around subtle bugs with shared
   libraries and/or small data systems where the user declares his own
   'environ'.  */
static char ***p_environ = &environ;
#endif

/*
 * _findenv --
 *	Returns pointer to value associated with name, if any, else NULL.
 *	Sets offset to be the offset of the name/value combination in the
 *	environmental array, for use by setenv(3) and unsetenv(3).
 *
 *	This routine *should* be a static; don't use it.
 */

char *
_findenv_r (struct _reent *reent_ptr,
	register const char *name,
	int *offset)
{
#ifdef __WARPOS__
  struct env_value *entry;
  char *result = NULL;

  /* DOS variables do not occupy slots in environ.  */
  if (offset)
    *offset = -1;
  if (!name || !*name || strchr (name, '='))
    return NULL;

  ENV_LOCK;
  for (entry = env_values; entry; entry = entry->next)
    if (!strcmp (name, entry->name))
      break;
  if (!entry)
    {
      size_t len = strlen (name) + 1;
      if (len > (size_t) -1 - sizeof (*entry))
        goto out;
      entry = _malloc_r (reent_ptr, sizeof (*entry) + len);
      if (!entry)
        goto out;
      memcpy (entry->name, name, len);
      entry->size = 128;
      entry->value = _malloc_r (reent_ptr, entry->size);
      if (!entry->value)
        {
          _free_r (reent_ptr, entry);
          goto out;
        }
      entry->next = env_values;
      env_values = entry;
    }

  for (;;)
    {
      LONG len = GetVar ((STRPTR) name, (STRPTR) entry->value,
                         (LONG) entry->size, GVF_BINARY_VAR);
      if (len < 0)
        break;
      /* A full buffer can mean truncation.  GetVar takes a signed size.  */
      if ((size_t) len + 1 < entry->size)
        {
          result = entry->value;
          break;
        }
      if (entry->size > LONG_MAX / 2)
        break;
      char *value = _realloc_r (reent_ptr, entry->value, entry->size * 2);
      if (!value)
        break;
      entry->value = value;
      entry->size *= 2;
    }
out:
  ENV_UNLOCK;
  return result;
#else
  register int len;
  register char **p;
  const char *c;

  ENV_LOCK;

  /* In some embedded systems, this does not get set.  This protects
     newlib from dereferencing a bad pointer.  */
  if (!*p_environ)
    {
      ENV_UNLOCK;
      return NULL;
    }

  c = name;
  while (*c && *c != '=')  c++;
 
  /* Identifiers may not contain an '=', so cannot match if does */
  if(*c != '=')
    {
    len = c - name;
    for (p = *p_environ; *p; ++p)
      if (!strncmp (*p, name, len))
        if (*(c = *p + len) == '=')
	{
	  *offset = p - *p_environ;
	  ENV_UNLOCK;
	  return (char *) (++c);
	}
    }
  ENV_UNLOCK;
  return NULL;
#endif
}

/*
 * _getenv_r --
 *	Returns ptr to value associated with name, if any, else NULL.
 */

char *
_getenv_r (struct _reent *reent_ptr,
	const char *name)
{
  int offset;

  return _findenv_r (reent_ptr, name, &offset);
}
