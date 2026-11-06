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

struct null_read                    /**< key with null value that was read */
{
  const struct json_object *parent; /**< JSON object containing the key */
  char *key;                        /**< key with null value */
};

struct json_read                   /**< read tracking state of one JSON file */
{
  struct json_object **read_items; /**< objects read via a key */
  int n_read_items;                /**< number of read items */
  int size_read_items;             /**< allocated size of array of read items */
  struct null_read *null_reads;    /**< keys with null value read via a key */
  int n_null_reads;                /**< number of null reads */
  int size_null_reads;             /**< allocated size of array of null reads */
  LPJfile **items;                 /**< all LPJfile items belonging to this JSON file */
  int n_items;                     /**< number of LPJfile items */
  int size_items;                  /**< allocated size of array of LPJfile items */
  JSON_read_filter filter;         /**< filter with ignore and only prefixes defined at command line */
  Bool check_json_read;            /**< check for variables never read? (TRUE/FALSE) */
};

struct json_read_filter   /**< array of config paths to ignore and to check only */
{
  char **ignore_prefixes; /**< array of config paths to ignore */
  int n_ignore;           /**< number of config paths to ignore */
  int size_ignore;        /**< allocated size of array of config paths to ignore */
  char **only_prefixes;   /**< array of config paths to check only */
  int n_only;             /**< number of config paths to check only */
  int size_only;          /**< allocated size of array of config paths to check only */
}; /**< definition of opaque datatype JSON_read_filter */

JSON_read_filter new_json_read_filter(void) /** \return pointer to new read filter or NULL on allocation error */
{
  JSON_read_filter read_filter;
  read_filter=new(struct json_read_filter);
  if(read_filter==NULL)
    return NULL;
  read_filter->ignore_prefixes=NULL;
  read_filter->n_ignore=0;
  read_filter->size_ignore=0;
  read_filter->only_prefixes=NULL;
  read_filter->n_only=0;
  read_filter->size_only=0;
  return read_filter;
} /* of 'new_json_read_filter' */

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

LPJfile *new_lpjfile(struct json_object *json,     /**< pointer to root JSON object */
                     Bool check_json_read,         /**< check variables never read (TRUE/FALSE) */
                     JSON_read_filter filter       /**< filter with ignore and only prefixes or NULL */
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
  read->filter=filter;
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

static Bool is_read_null(const struct json_read *read,     /**< pointer to read tracking state */
                         const struct json_object *parent, /**< JSON object containing the key */
                         const char *key                   /**< key with null value */
                        )                                  /** \return TRUE if null value of parent was read */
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

static Bool is_read(const struct json_read *read,  /**< pointer to read tracking state */
                    const struct json_object *item /**< pointer to JSON object to check */
                   )                               /** \return TRUE if item was read via a key */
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

Bool json_read_set_ignore(JSON_read_filter read_filter,         /**< filter to add prefixes to */
                          const char *list /**< comma-separated list of config paths or NULL */
                         )                 /** \return TRUE if at least one config path was added */
{
  if(read_filter==NULL || list==NULL)
    return FALSE;
  return add_prefixes(&read_filter->ignore_prefixes,&read_filter->n_ignore,&read_filter->size_ignore,list)>0;
} /* of 'json_read_set_ignore' */

Bool json_read_set_only(JSON_read_filter read_filter,           /**< filter to add prefixes to */
                        const char *list /**< comma-separated list of config paths or NULL */
                       )                 /** \return TRUE if at least one config path was added */
{
  if(read_filter==NULL || list==NULL)
    return FALSE;
  return add_prefixes(&read_filter->only_prefixes,&read_filter->n_only,&read_filter->size_only,list)>0;
} /* of 'json_read_set_only' */

static Bool matches_prefixes(const char *path, /**< dotted path of a config variable */
                             char **prefixes,  /**< array of config paths */
                             int n             /**< number of config paths in array */
                            )                  /** \return TRUE if path matches one of the prefixes */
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

static Bool is_ignored(const char *path,            /**< dotted path of a config variable */
                       const struct json_read *read /**< pointer to read tracking state */
                       )                            /** \return TRUE if path is ignored */
{
  return read->filter!=NULL && matches_prefixes(path,read->filter->ignore_prefixes,read->filter->n_ignore);
} /* of 'is_ignored' */

static Bool is_only(const char *path,            /**< dotted path of a config variable */
                    const struct json_read *read /**< pointer to read tracking state */
                   )                             /** \return TRUE if path matches an only prefix */
{
  return read->filter!=NULL && matches_prefixes(path,read->filter->only_prefixes,read->filter->n_only);
} /* of 'is_only' */

static void report_unread_rec(struct json_object *item,     /**< pointer to JSON object to check */
                              const struct json_read *read, /**< pointer to read tracking state */
                              const char *path              /**< dotted path of the config variable */
                             )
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
        selected=(read->filter==NULL || read->filter->n_only==0) || is_only(newpath,read);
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

void free_json_read_filter(JSON_read_filter read_filter /**< pointer to read filter or NULL */
                          )
{
  int i;
  if(read_filter!=NULL)
  {
    for(i=0;i<read_filter->n_ignore;i++)
      free(read_filter->ignore_prefixes[i]);
    free(read_filter->ignore_prefixes);
    for(i=0;i<read_filter->n_only;i++)
      free(read_filter->only_prefixes[i]);
    free(read_filter->only_prefixes);
    free(read_filter);
  }
} /* of 'free_json_read_filter' */
