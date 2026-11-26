/**************************************************************************************/
/**                                                                                \n**/
/**                 j  s  o  n  _  d  u  p  c  h  e  c  k  .  c                    \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Detection of duplicate keys in JSON text                                   \n**/
/**     JSON parsers usually silently keep the last value of duplicated keys       \n**/
/**     This streaming scanner detects such duplicates while the text is read      \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <json-c/json.h>
#include "types.h"
#include "errmsg.h"

#define CONTAINER_INCR 16   /* allocation increment for stack of open containers */
#define TOKEN_INCR 64       /* allocation increment for string token buffer */
#define checkname(ptr,name) if((ptr)==NULL) fail(ALLOC_MEMORY_ERR,TRUE,FALSE,"Cannot allocate memory for '%s' in %s()",name,__FUNCTION__)

enum state {ST_NORMAL, ST_SLASH, ST_LINE_COMMENT, ST_BLOCK_COMMENT, ST_BLOCK_COMMENT_STAR,
            ST_STRING, ST_STRING_ESC, ST_TOKEN};

struct dupcheck
{
  struct json_object **set;  /**< set of keys already seen for each open object */
  char **contkey;            /**< key which introduced the container at this level */
  char **objkey;             /**< last key read within the container at this level */
  Bool *isobject;            /**< container type at this level */
  int top;                   /**< index of innermost open container (-1: none) */
  int size;                  /**< allocated size of container stack */
  int state;                 /**< scanner state */
  char *token;               /**< raw text of string token (without quotes) */
  int n_token;               /**< number of chars in token */
  int size_token;            /**< allocated size of token buffer */
  char *decoded;             /**< decoded string token waiting for key/value decision */
  Bool duplicate;            /**< TRUE if duplicate key was detected */
  String dup_path;           /**< path of duplicate key */
};

/* realloc with memory failure check via fail() */
static void *duprealloc(void *ptr,size_t size,const char *name)
{
  void *p;
  p=realloc(ptr,size);
  checkname(p,name);
  return p;
} /* of 'duprealloc' */

/* strdup with memory failure check via fail() */
static char *dupstrdup(const char *s,const char *name)
{
  char *p;
  p=strdup(s);
  checkname(p,name);
  return p;
} /* of 'dupstrdup' */

/* allocate and initialize a duplicate-key checker */
Dupcheck *dupcheck_new(void)  /** \return pointer to new duplicate-key checker or NULL on allocation error */
{
  Dupcheck *d;
  if((d=malloc(sizeof(*d)))==NULL)
  {
    printallocerr("dupcheck");
    return NULL;
  }
  d->size=CONTAINER_INCR;
  d->top=-1;
  d->state=ST_NORMAL;
  d->token=NULL;
  d->n_token=0;
  d->size_token=0;
  d->decoded=NULL;
  d->duplicate=FALSE;
  d->dup_path[0]='\0';
  if((d->set=malloc(d->size*sizeof(*d->set)))==NULL ||
     (d->contkey=malloc(d->size*sizeof(*d->contkey)))==NULL ||
     (d->objkey=malloc(d->size*sizeof(*d->objkey)))==NULL ||
     (d->isobject=malloc(d->size*sizeof(*d->isobject)))==NULL)
  {
    printallocerr("dupcheck");
    return NULL;
  }
  return d;
} /* of 'dupcheck_new' */

/* free all memory allocated by a duplicate-key checker */
void dupcheck_free(Dupcheck *d     /**< pointer to duplicate-key checker or NULL */
                  )
{
  int i;
  if(d==NULL)
    return;
  for(i=0;i<=d->top;i++)
  {
    json_object_put(d->set[i]);
    free(d->contkey[i]);
    free(d->objkey[i]);
  }
  free(d->set);
  free(d->contkey);
  free(d->objkey);
  free(d->isobject);
  free(d->token);
  free(d->decoded);
  free(d);
} /* of 'dupcheck_free' */

/* open a new object/array level on the stack of open containers */
static void push_container(Dupcheck *d,Bool isobject)
{
  char *name=NULL;
  if(d->top>=0 && d->objkey[d->top]!=NULL)
    name=dupstrdup(d->objkey[d->top],"dupcheck.contkey");
  if(d->top+1==d->size)
  {
    d->size*=2;
    d->set=duprealloc(d->set,d->size*sizeof(*d->set),"dupcheck.set");
    d->contkey=duprealloc(d->contkey,d->size*sizeof(*d->contkey),"dupcheck.contkey");
    d->objkey=duprealloc(d->objkey,d->size*sizeof(*d->objkey),"dupcheck.objkey");
    d->isobject=duprealloc(d->isobject,d->size*sizeof(*d->isobject),"dupcheck.isobject");
  }
  d->isobject[++d->top]=isobject;
  d->contkey[d->top]=name;
  d->objkey[d->top]=NULL;
  d->set[d->top]=isobject ? json_object_new_object() : NULL;
} /* of 'push_container' */

/* close innermost container and release its key set */
static void pop_container(Dupcheck *d)
{
  if(d->top<0)
    return;
  json_object_put(d->set[d->top]);
  free(d->contkey[d->top]);
  free(d->objkey[d->top]);
  --d->top;
} /* of 'pop_container' */

/* append a char to the raw string token buffer, growing it as needed */
static void token_add(Dupcheck *d,char c)
{
  if(d->n_token+1>=d->size_token)   /* keep space for terminating null */
    d->token=duprealloc(d->token,(d->size_token+=TOKEN_INCR),"dupcheck.token");
  d->token[d->n_token++]=c;
  d->token[d->n_token]='\0';
} /* of 'token_add' */

/* decode raw (escaped) string token to its final value,
   identical to what the JSON parser stores as object key */
static char *decode_token(const Dupcheck *d)
{
  char *quoted;
  char *decoded=NULL;
  struct json_object *obj;
  quoted=malloc(d->n_token+3);
  check(quoted);
  quoted[0]='"';
  if(d->n_token>0)
    memcpy(quoted+1,d->token,d->n_token);
  quoted[d->n_token+1]='"';
  quoted[d->n_token+2]='\0';
  if((obj=json_tokener_parse(quoted))!=NULL)
  {
    if(json_object_get_type(obj)==json_type_string)
      decoded=dupstrdup(json_object_get_string(obj),"dupcheck.decoded");
    json_object_put(obj);
  }
  free(quoted);
  if(decoded==NULL)       /* malformed escapes: JSON parser reports error anyway */
    decoded=dupstrdup(d->n_token>0 ? d->token : "","dupcheck.decoded");
  return decoded;
} /* of 'decode_token' */

/* discard the decoded token and reset the token buffer */
static void clear_token(Dupcheck *d)
{
  free(d->decoded);
  d->decoded=NULL;
  d->n_token=0;
} /* of 'clear_token' */

/* record duplicate key along with its dotted path */
static void set_duplicate(Dupcheck *d,const char *key)
{
  int i;
  String path,newpath;
  path[0]='\0';
  for(i=0;i<=d->top;i++)
    if(d->contkey[i]!=NULL)
    {
      snprintf(newpath,sizeof(newpath),"%s%s%s",path,
               *(path)=='\0' ? "" : ".",d->contkey[i]);
      snprintf(path,sizeof(path),"%s",newpath);
    }
  snprintf(newpath,sizeof(newpath),"%s%s%s",path,
           *(path)=='\0' ? "" : ".",key);
  snprintf(d->dup_path,sizeof(d->dup_path),"%s",newpath);
  d->duplicate=TRUE;
} /* of 'set_duplicate' */

/* check whether key already occurs in the current object; register it otherwise */
static Bool key_is_duplicate(Dupcheck *d,const char *key)
{
  if(json_object_object_get_ex(d->set[d->top],key,NULL))
    return TRUE;
  json_object_object_add(d->set[d->top],key,json_object_new_int(0));
  return FALSE;
} /* of 'key_is_duplicate' */

/* check for JSON whitespace character */
static Bool is_white(char c)
{
  return c==' ' || c=='\t' || c=='\r' || c=='\n';
} /* of 'is_white' */

/* process a significant char in normal state: start strings, containers, or comments */
static void handle_char(Dupcheck *d,char c)
{
  switch(c)
  {
    case '"':
      d->n_token=0;
      d->state=ST_STRING;
      break;
    case '{':
      push_container(d,TRUE);
      break;
    case '[':
      push_container(d,FALSE);
      break;
    case '}':
    case ']':
      pop_container(d);
      break;
    case '/':
      d->state=ST_SLASH;
      break;
    default:
      break;
  }
} /* of 'handle_char' */

/* scan the next line of JSON text for duplicate object keys */
const char *dupcheck_feed(Dupcheck *d,     /**< pointer to duplicate-key checker */
                          const char *line /**< next line of JSON text */
                         )                 /** \return path of duplicate key or NULL if none detected */
{
  const char *ptr;
  if(d->duplicate)
    return d->dup_path;
  for(ptr=line;*ptr!='\0';++ptr)
  {
    switch(d->state)
    {
      case ST_NORMAL:
        handle_char(d,*ptr);
        break;
      case ST_SLASH:
        if(*ptr=='/')
          d->state=ST_LINE_COMMENT;
        else if(*ptr=='*')
          d->state=ST_BLOCK_COMMENT;
        else
        {
          d->state=ST_NORMAL;
          handle_char(d,*ptr);
        }
        break;
      case ST_LINE_COMMENT:
        break;
      case ST_BLOCK_COMMENT:
        if(*ptr=='*')
          d->state=ST_BLOCK_COMMENT_STAR;
        break;
      case ST_BLOCK_COMMENT_STAR:
        if(*ptr=='/')
          d->state=ST_NORMAL;
        else if(*ptr!='*')
          d->state=ST_BLOCK_COMMENT;
        break;
      case ST_STRING:
        if(*ptr=='\\')
        {
          token_add(d,*ptr);
          d->state=ST_STRING_ESC;
        }
        else if(*ptr=='"')
        {
          d->decoded=decode_token(d);
          d->n_token=0;
          d->state=ST_TOKEN;
        }
        else
          token_add(d,*ptr);
        break;
      case ST_STRING_ESC:
        token_add(d,*ptr);
        d->state=ST_STRING;
        break;
      case ST_TOKEN:      /* string token complete, wait for ':' to decide key/value */
        if(is_white(*ptr))
          break;
        if(*ptr==':')
        {
          if(d->top>=0 && d->isobject[d->top])
          {
            if(key_is_duplicate(d,d->decoded))
            {
              set_duplicate(d,d->decoded);
              return d->dup_path;
            }
            free(d->objkey[d->top]);
            d->objkey[d->top]=dupstrdup(d->decoded,"dupcheck.objkey");
          }
          clear_token(d);
          d->state=ST_NORMAL;
        }
        else
        {
          clear_token(d);
          d->state=ST_NORMAL;
          handle_char(d,*ptr);
        }
        break;
    }
  }
  /* end of line: comments terminated by newline; unterminated string tokens
     cannot happen in valid JSON (parser will report the error) */
  switch(d->state)
  {
    case ST_LINE_COMMENT:
    case ST_SLASH:
    case ST_STRING:
    case ST_STRING_ESC:
      clear_token(d);
      d->state=ST_NORMAL;
      break;
    default:
      break;
  }
  return NULL;
} /* of 'dupcheck_feed' */
