/**************************************************************************************/
/**                                                                                \n**/
/**                   j  s  o  n  _  r  e  a  d  .  c                              \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Tracking of JSON objects read from the configuration file                  \n**/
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

static struct json_object **read_items=NULL;
static int n_read_items=0;
static int size_read_items=0;

struct null_read
{
  const struct json_object *parent;
  char *key;
};

static struct null_read *null_reads=NULL;
static int n_null_reads=0;
static int size_null_reads=0;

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
    if((null_reads=realloc(null_reads,(size_null_reads+=NULL_READS_INCR)*sizeof(*null_reads)))==NULL)
    {
      printallocerr("null_reads");
      exit(EXIT_FAILURE);
    }
  }
  null_reads[n_null_reads].parent=parent;
  if((null_reads[n_null_reads].key=strdup(key))==NULL)
  {
    printallocerr("null_reads");
    exit(EXIT_FAILURE);
  }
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
    if((read_items=realloc(read_items,(size_read_items+=READ_ITEMS_INCR)*sizeof(*read_items)))==NULL)
    {
      printallocerr("read_items");
      exit(EXIT_FAILURE);
    }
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

static void report_unread_rec(struct json_object *item,const char *path)
{
  struct json_object *val;
  struct json_object_iterator it,it_end;
  const char *key;
  char newpath[STRING_LEN];
  int i,n;
  switch(json_object_get_type(item))
  {
    case json_type_object:
      it_end=json_object_iter_end(item);
      for(it=json_object_iter_begin(item);!json_object_iter_equal(&it,&it_end);json_object_iter_next(&it))
      {
        key=json_object_iter_peek_name(&it);
        val=json_object_iter_peek_value(&it);
        snprintf(newpath,sizeof(newpath),"%s%s%s",path,(*path=='\0') ? "" : ".",key);
        if(json_object_get_type(val)==json_type_null)
        {
          if(!is_read_null(item,key))
            fprintf(stderr,"WARNING052: Variable '%s' is defined in configuration file but never read.\n",newpath);
          continue;  /* null values have no address and thus cannot be marked as read */
        }
        if(!is_read(val))
          fprintf(stderr,"WARNING052: Variable '%s' is defined in configuration file but never read.\n",newpath);
        else
          report_unread_rec(val,newpath);
      }
      break;
    case json_type_array:
      n=json_object_array_length(item);
      for(i=0;i<n;i++)
      {
        snprintf(newpath,sizeof(newpath),"%s[%d]",path,i);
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
    free(null_reads[i].key);
  free(null_reads);
  null_reads=NULL;
  n_null_reads=0;
  size_null_reads=0;
} /* of 'free_json_read' */
