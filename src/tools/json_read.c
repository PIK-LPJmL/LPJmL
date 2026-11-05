/**************************************************************************************/
/**                                                                                \n**/
/**                   j  s  o  n  _  r  e  a  d  .  c                              \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Tracking of JSON objects read from the configuration file                  \n**/
/**     The read tracking state belongs to the LPJfile struct of each JSON file,   \n**/
/**     so reads from JSON metafiles are tracked separately from the               \n**/
/**     configuration file                                                         \n**/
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

#define READ_ITEMS_INCR 256    /* allocation increment for array of read items */
#define NULL_READS_INCR 64     /* allocation increment for array of read null values */
#define FILE_ITEMS_INCR 64     /* allocation increment for array of items of a JSON file */
#define PREFIX_INCR 8          /* allocation increment for arrays of path prefixes */

struct null_read
{
  const struct json_object *parent;
  char *key;
};

struct json_read                 /* read tracking state of one JSON file */
{
  struct json_object **read_items; /* objects read via a key */
  int n_read_items;
  int size_read_items;
  struct null_read *null_reads;  /* keys with null value read via a key */
  int n_null_reads;
  int size_null_reads;
  LPJfile **items;               /* all LPJfile items belonging to this JSON file */
  int n_items;
  int size_items;
  char **ignore_prefixes;        /* shallow copy of prefixes defined at command line */
  int n_ignore;
  char **only_prefixes;          /* shallow copy of prefixes defined at command line */
  int n_only;
  Bool check_json_read;          /* check for variables never read? (TRUE/FALSE) */
};

/* prefixes defined at command line before any JSON file is parsed */

static char **ignore_prefixes=NULL;
static int n_ignore=0;
static int size_ignore=0;

static char **only_prefixes=NULL;
static int n_only=0;
static int size_only=0;

static void add_item(struct json_read *read,    /**< pointer to read tracking state */
                     LPJfile *item               /**< pointer to LPJfile item */
                    )
{
  if(read->n_items==read->size_items)
  {
    read->items=realloc(read->items,(read->size_items+=FILE_ITEMS_INCR)*sizeof(*read->items));
    check(read->items);
  }
  read->items[read->n_items++]=item;
} /* of 'add_item' */

static char **copy_prefixes(char **prefixes,    /**< array of config paths or NULL */
                            int n               /**< number of config paths in array */
                           )                    /** \return copy of array of config paths or NULL */
{
  char **ptrs;
  if(n==0)
    return NULL;
  ptrs=malloc(n*sizeof(*ptrs));
  check(ptrs);
  memcpy(ptrs,prefixes,n*sizeof(*ptrs));
  return ptrs;
} /* of 'copy_prefixes' */

LPJfile *new_lpjfile(struct json_object *json,     /**< pointer to root JSON object */
                     Bool check_json_read          /**< check variables never read (TRUE/FALSE) */
                   )                               /** \return pointer to new LPJfile object */
{
  struct json_read *read;
  LPJfile *file;
  read=new(struct json_read);
  check(read);
  read->check_json_read=check_json_read;
  read->read_items=NULL;
  read->n_read_items=0;
  read->size_read_items=0;
  read->null_reads=NULL;
  read->n_null_reads=0;
  read->size_null_reads=0;
  read->items=NULL;
  read->n_items=0;
  read->size_items=0;
  read->ignore_prefixes=copy_prefixes(ignore_prefixes,n_ignore);
  read->n_ignore=n_ignore;
  read->only_prefixes=copy_prefixes(only_prefixes,n_only);
  read->n_only=n_only;
  file=new(LPJfile);
  check(file);
  file->json=json;
  file->read=read;
  add_item(read,file);
  return file;
} /* of 'new_lpjfile' */

LPJfile *lpjfile_item(const LPJfile *file,      /**< pointer to parent LPJfile object */
                      struct json_object *item  /**< pointer to JSON object of the item */
                     )                          /** \return pointer to new LPJfile item or NULL */
{
  LPJfile *ret;
  if(item==NULL)
    return NULL;
  ret=new(LPJfile);
  check(ret);
  ret->json=item;
  ret->read=file->read;
  add_item(file->read,ret);
  return ret;
} /* of 'lpjfile_item' */

void json_mark_read_null(const LPJfile *parent,    /**< pointer to parent LPJfile object */
                         const char *key           /**< key with null value */
                        )
{
  int i;
  struct json_read *read;
  if(parent==NULL || !parent->read->check_json_read)
    return;
  read=parent->read;
  for(i=0;i<read->n_null_reads;i++)
    if(read->null_reads[i].parent==parent->json && !strcmp(read->null_reads[i].key,key))
      return;
  if(read->n_null_reads==read->size_null_reads)
  {
    read->null_reads=realloc(read->null_reads,(read->size_null_reads+=NULL_READS_INCR)*sizeof(*read->null_reads));
    check(read->null_reads);
  }
  read->null_reads[read->n_null_reads].parent=parent->json;
  read->null_reads[read->n_null_reads].key=strdup(key);
  check(read->null_reads[read->n_null_reads].key);
  ++read->n_null_reads;
} /* of 'json_mark_read_null' */

static Bool is_read_null(const struct json_read *read,   /**< pointer to read tracking state */
                         const struct json_object *parent,
                         const char *key
                        )
{
  int i;
  for(i=0;i<read->n_null_reads;i++)
    if(read->null_reads[i].parent==parent && !strcmp(read->null_reads[i].key,key))
      return TRUE;
  return FALSE;
} /* of 'is_read_null' */

void json_mark_read(const LPJfile *file,        /**< pointer to LPJfile object of the JSON file */
                    struct json_object *item    /**< pointer to JSON object read via a key */
                   )
{
  int i;
  struct json_read *read;
  if(file==NULL || item==NULL || !file->read->check_json_read)
    return;
  read=file->read;
  for(i=0;i<read->n_read_items;i++)
    if(read->read_items[i]==item)
      return;
  if(read->n_read_items==read->size_read_items)
  {
    read->read_items=realloc(read->read_items,(read->size_read_items+=READ_ITEMS_INCR)*sizeof(*read->read_items));
    check(read->read_items);
  }
  read->read_items[read->n_read_items++]=item;
} /* of 'json_mark_read' */

static Bool is_read(const struct json_read *read,       /**< pointer to read tracking state */
                    const struct json_object *item
                   )
{
  int i;
  for(i=0;i<read->n_read_items;i++)
    if(read->read_items[i]==item)
      return TRUE;
  return FALSE;
} /* of 'is_read' */

void free_lpjfile(LPJfile *file                  /**< pointer to root LPJfile object */
                 )
{
  struct json_read *read;
  int i;
  if(file==NULL)
    return;
  read=file->read;
  json_object_put(file->json);
  for(i=0;i<read->n_items;i++)
    free(read->items[i]);
  free(read->items);
  free(read->read_items);
  for(i=0;i<read->n_null_reads;i++)
  {
    free(read->null_reads[i].key);
    read->null_reads[i].key=NULL;
  }
  free(read->null_reads);
  free(read->ignore_prefixes);
  free(read->only_prefixes);
  free(read);
} /* of 'free_lpjfile' */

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

static Bool matches_prefixes(const char *path,    /**< dotted path of a config variable */
                             char **prefixes,     /**< array of config paths */
                             int n                /**< number of config paths in array */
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

static Bool is_ignored(const char *path,          /**< dotted path of a config variable */
                       const struct json_read *read /**< pointer to read tracking state */
                      )
{
  return matches_prefixes(path,read->ignore_prefixes,read->n_ignore);
} /* of 'is_ignored' */

static Bool is_only(const char *path,             /**< dotted path of a config variable */
                    const struct json_read *read  /**< pointer to read tracking state */
                   )
{
  return matches_prefixes(path,read->only_prefixes,read->n_only);
} /* of 'is_only' */

static void report_unread_rec(struct json_object *item,const struct json_read *read,const char *path)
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
        if(is_ignored(newpath,read))
          continue;
        selected=(read->n_only==0) || is_only(newpath,read);
        if(json_object_get_type(val)==json_type_null)
        {
          if(selected && !is_read_null(read,item,key))
            fprintf(stderr,"REMARK005: Variable '%s' is defined in configuration file but never read.\n",newpath);
          continue;  /* null values have no address and thus cannot be marked as read */
        }
        if(!is_read(read,val))
        {
          if(selected)
            fprintf(stderr,"REMARK005: Variable '%s' is defined in configuration file but never read.\n",newpath);
        }
        else
          report_unread_rec(val,read,newpath);
      }
      break;
    case json_type_array:
      n=json_object_array_length(item);
      for(i=0;i<n;i++)
      {
        snprintf(newpath,sizeof(newpath),"%s[%d]",path,i);
        if(is_ignored(newpath,read))
          continue;
        report_unread_rec(json_object_array_get_idx(item,i),read,newpath);
      }
      break;
    default:
      break;
  }
} /* of 'report_unread_rec' */

void json_report_unread(const LPJfile *file /**< pointer to LPJfile object to check */
                       )
{
  if(file!=NULL && file->read->check_json_read)
    report_unread_rec(file->json,file->read,"");
} /* of 'json_report_unread' */

void free_json_read(void)
{
  int i;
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
