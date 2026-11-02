/**************************************************************************************/
/**                                                                                \n**/
/**                   j  s  o  n  _  r  e  a  d  .  c                              \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Tracking of JSON objects read from the configuration file                  \n**/
/**     Reads from JSON metafiles are handled in separate scopes                   \n**/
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

#define READ_ITEMS_INCR 256   /* allocation increment for array of read items */
#define NULL_READS_INCR 64    /* allocation increment for array of read null values */
#define SCOPE_INCR 8          /* allocation increment for array of read scopes */
#define PREFIX_INCR 8         /* allocation increment for arrays of path prefixes */

static struct json_object **read_items=NULL;
static int n_read_items=0;
static int size_read_items=0;

struct read_scope
{
  int n_read_items;
  int n_null_reads;
};

static struct read_scope *scopes=NULL;
static int n_scopes=0;
static int size_scopes=0;

struct null_read
{
  const struct json_object *parent;
  char *key;
};

static struct null_read *null_reads=NULL;
static int n_null_reads=0;
static int size_null_reads=0;

static char **ignore_prefixes=NULL;
static int n_ignore=0;
static int size_ignore=0;

static char **only_prefixes=NULL;
static int n_only=0;
static int size_only=0;

void json_mark_read_null(const LPJfile *parent,    /**< pointer to parent JSON object */
                         const char *key           /**< key with null value */
                        )
{
  int i;
  for(i=0;i<n_null_reads;i++)
    if(null_reads[i].parent==parent && !strcmp(null_reads[i].key,key))
      return;
  if(n_null_reads==size_null_reads)
  {
    null_reads=realloc(null_reads,(size_null_reads+=NULL_READS_INCR)*sizeof(*null_reads));
    check(null_reads);
  }
  null_reads[n_null_reads].parent=parent;
  null_reads[n_null_reads].key=strdup(key);
  check(null_reads[n_null_reads].key);
  ++n_null_reads;
} /* of 'json_mark_read_null' */

static Bool is_read_null(const struct json_object *parent,const char *key)
{
  int i;
  for(i=0;i<n_null_reads;i++)
    if(null_reads[i].parent==parent && !strcmp(null_reads[i].key,key))
      return TRUE;
  return FALSE;
} /* of 'is_read_null' */

void json_mark_read(LPJfile *item /**< pointer to JSON object read via a key */
                   )
{
  int i;
  if(item==NULL)
    return;
  for(i=0;i<n_read_items;i++)
    if(read_items[i]==item)
      return;
  if(n_read_items==size_read_items)
  {
    read_items=realloc(read_items,(size_read_items+=READ_ITEMS_INCR)*sizeof(*read_items));
    check(read_items);
  }
  read_items[n_read_items++]=item;
} /* of 'json_mark_read' */

static Bool is_read(const struct json_object *item)
{
  int i;
  for(i=0;i<n_read_items;i++)
    if(read_items[i]==item)
      return TRUE;
  return FALSE;
} /* of 'is_read' */

void json_read_scope_open(void)
{
  if(n_scopes==size_scopes)
  {
    scopes=realloc(scopes,(size_scopes+=SCOPE_INCR)*sizeof(*scopes));
    check(scopes);
  }
  scopes[n_scopes].n_read_items=n_read_items;
  scopes[n_scopes].n_null_reads=n_null_reads;
  ++n_scopes;
} /* of 'json_read_scope_open' */

void json_read_scope_close(void)
{
  int i;
  if(n_scopes<=0)
    return;
  --n_scopes;
  for(i=scopes[n_scopes].n_null_reads;i<n_null_reads;i++)
  {
    free(null_reads[i].key);
    null_reads[i].key=NULL;
  }
  n_null_reads=scopes[n_scopes].n_null_reads;
  n_read_items=scopes[n_scopes].n_read_items;
  if(n_read_items==0)
  {
    free(read_items);
    read_items=NULL;
    size_read_items=0;
  }
  if(n_null_reads==0)
  {
    free(null_reads);
    null_reads=NULL;
    size_null_reads=0;
  }
  if(n_scopes==0)
  {
    free(scopes);
    scopes=NULL;
    size_scopes=0;
  }
} /* of 'json_read_scope_close' */

static int add_prefixes(char ***prefixes,  /**< pointer to array of config paths */
                        int *n,            /**< number of config paths stored */
                        int *size,         /**< allocated size of array */
                        const char *list   /**< comma-separated list of config paths */
                       )                   /** \return number of config paths added */
{
  const char *start,*end;
  size_t len;
  int count=0;
  char *item;
  start=list;
  for(;;)
  {
    end=(strchr(start,',')==NULL) ? start+strlen(start) : strchr(start,',');
    while(end>start && (*(end-1)==' ' || *(end-1)=='\t'))
      --end;
    while(start<end && (*start==' ' || *start=='\t'))
      ++start;
    if((len=end-start)>0)
    {
      item=malloc(len+1);
      check(item);
      memcpy(item,start,len);
      item[len]='\0';
      if(*n==*size)
      {
        *prefixes=realloc(*prefixes,(*size+=PREFIX_INCR)*sizeof(**prefixes));
        check(*prefixes);
      }
      (*prefixes)[(*n)++]=item;
      ++count;
    }
    if(*end=='\0')
      break;
    start=end+1;
  }
  return count;
} /* of 'add_prefixes' */

Bool json_read_set_ignore(const char *list /**< comma-separated list of config paths or NULL */
                         )                 /** \return TRUE if at least one config path was added */
{
  if(list==NULL)
    return FALSE;
  return add_prefixes(&ignore_prefixes,&n_ignore,&size_ignore,list)>0;
} /* of 'json_read_set_ignore' */

Bool json_read_set_only(const char *list /**< comma-separated list of config paths or NULL */
                       )                 /** \return TRUE if at least one config path was added */
{
  if(list==NULL)
    return FALSE;
  return add_prefixes(&only_prefixes,&n_only,&size_only,list)>0;
} /* of 'json_read_set_only' */

static Bool matches_prefixes(const char *path,     /**< dotted path of a config variable */
                             char **prefixes,      /**< array of config paths */
                             int n                 /**< number of config paths in array */
                            )
{
  int i;
  size_t len;
  for(i=0;i<n;i++)
  {
    len=strlen(prefixes[i]);
    if(!strncmp(path,prefixes[i],len) &&
       (path[len]=='\0' || path[len]=='.' || path[len]=='['))
      return TRUE;
  }
  return FALSE;
} /* of 'matches_prefixes' */

static Bool is_ignored(const char *path /**< dotted path of a config variable */
                      )
{
  return matches_prefixes(path,ignore_prefixes,n_ignore);
} /* of 'is_ignored' */

static Bool is_only(const char *path /**< dotted path of a config variable */
                   )
{
  return matches_prefixes(path,only_prefixes,n_only);
} /* of 'is_only' */

static void report_unread_rec(struct json_object *item,const char *path)
{
  struct json_object *val;
  struct json_object_iterator it,it_end;
  const char *key;
  char newpath[STRING_LEN];
  int i,n;
  Bool selected;
  switch(json_object_get_type(item))
  {
    case json_type_object:
      it_end=json_object_iter_end(item);
      for(it=json_object_iter_begin(item);!json_object_iter_equal(&it,&it_end);json_object_iter_next(&it))
      {
        key=json_object_iter_peek_name(&it);
        val=json_object_iter_peek_value(&it);
        snprintf(newpath,sizeof(newpath),"%s%s%s",path,(*path=='\0') ? "" : ".",key);
        if(is_ignored(newpath))
          continue;
        selected=(n_only==0) || is_only(newpath);
        if(json_object_get_type(val)==json_type_null)
        {
          if(selected && !is_read_null(item,key))
            fprintf(stderr,"REMARK005: Variable '%s' is defined in configuration file but never read.\n",newpath);
          continue;  /* null values have no address and thus cannot be marked as read */
        }
        if(!is_read(val))
        {
          if(selected)
            fprintf(stderr,"REMARK005: Variable '%s' is defined in configuration file but never read.\n",newpath);
        }
        else
          report_unread_rec(val,newpath);
      }
      break;
    case json_type_array:
      n=json_object_array_length(item);
      for(i=0;i<n;i++)
      {
        snprintf(newpath,sizeof(newpath),"%s[%d]",path,i);
        if(is_ignored(newpath))
          continue;
        report_unread_rec(json_object_array_get_idx(item,i),newpath);
      }
      break;
    default:
      break;
  }
} /* of 'report_unread_rec' */

void json_report_unread(const LPJfile *file /**< pointer to JSON tree to check */
                       )
{
  report_unread_rec((struct json_object *)file,"");
} /* of 'json_report_unread' */

void free_json_read(void)
{
  int i;
  free(read_items);
  read_items=NULL;
  n_read_items=0;
  size_read_items=0;
  for(i=0;i<n_null_reads;i++)
  {
    free(null_reads[i].key);
    null_reads[i].key=NULL;
  }
  free(null_reads);
  null_reads=NULL;
  n_null_reads=0;
  size_null_reads=0;
  free(scopes);
  scopes=NULL;
  n_scopes=0;
  size_scopes=0;
  for(i=0;i<n_ignore;i++)
  {
    free(ignore_prefixes[i]);
    ignore_prefixes[i]=NULL;
  }
  free(ignore_prefixes);
  ignore_prefixes=NULL;
  n_ignore=0;
  size_ignore=0;
  for(i=0;i<n_only;i++)
  {
    free(only_prefixes[i]);
    only_prefixes[i]=NULL;
  }
  free(only_prefixes);
  only_prefixes=NULL;
  n_only=0;
  size_only=0;
} /* of 'free_json_read' */
