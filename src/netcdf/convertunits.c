/**************************************************************************************/
/**                                                                                \n**/
/**              c  o  n  v  e  r  u  n  i  t  s  .  c                             \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Function converts units using udunits2                                     \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#include "lpj.h"

#ifdef USE_UDUNITS
#include <stdarg.h>
#include <udunits2.h>
#endif

#ifdef USE_UDUNITS

static int unit_error_message_handler(const char *fmt, va_list args)
{
#ifndef DEBUG
  ut_status last_status = ut_get_status();
  // Silence parsing errors, because we simply use the default unit system.
  if (last_status == UT_PARSE)
    return 0;
  // Silence converter errors, because we catch them ourselves.
  if (last_status == UT_MEANINGLESS)
    return 0;
#endif
  return ut_write_to_stderr(fmt, args);
} /* of 'unit_error_message_handler' */

#endif

Bool convertunits(double *slope,        /**< slope */
                  double *intercept,    /**< intercept */
                  const char *fromstr,  /**< unit to convert from */
                  const char *tostr,    /**< unit to convert to */
                  const char *var,      /**< variable name */
                  const char *filename, /**< filename */
                  Bool isout            /**< error output enabled (TRUE/FALSE) */
                 )                      /** \return TRUE on error */
{
#ifdef USE_UDUNITS
  ut_system* unit_system;
  ut_unit *from,*to;
  cv_converter *conv;
#endif
  if(!strcmp(fromstr,tostr))
  {
    *slope=1;
    *intercept=0;
    return FALSE;
  }
#ifdef USE_UDUNITS
  /* suppress warning message from udunits */
  ut_set_error_message_handler(unit_error_message_handler);
  unit_system=ut_read_xml(NULL);
  if(unit_system==NULL)
  {
    *slope=1;
    *intercept=0;
    if(isout)
      fprintf(stderr,"ERROR430: Cannot initialize udunits2, no conversion from %s to %s for variable %s in '%s' possible.\n",
              fromstr,tostr,var,filename);
    return TRUE;
  }
  from=ut_parse(unit_system, fromstr, UT_ASCII);
  if(from==NULL)
  {
    if(isout)
      fprintf(stderr,"WARNING404: Invalid unit %s for variable %s in '%s', assume none.\n",fromstr,var,filename);
    *slope=1;
    *intercept=0;
    ut_free_system(unit_system);
    return TRUE;
  }
  to = ut_parse(unit_system, tostr, UT_ASCII);
  if(to==NULL)
  {
    if(isout)
      fprintf(stderr,"WARNING410: Invalid unit %s to convert to for variable %s, assume none.\n",tostr,var);
    *slope=1;
    *intercept=0;
    ut_free(from);
    ut_free_system(unit_system);
    return TRUE;
  }
  conv = ut_get_converter(from, to);
  if(conv==NULL)
  {
    if(isout)
      fprintf(stderr,"WARNING401: Invalid conversion for %s from %s to %s in '%s', assume none.\n",
              var,fromstr,tostr,filename);
    *slope=1;
    *intercept=0;
  }
  else
  {
    *intercept = cv_convert_double(conv, 0.0);
    *slope = cv_convert_double(conv, 1.0) - *intercept;
  }
  cv_free(conv);
  ut_free(from);
  ut_free(to);
#ifdef DEBUG
  printf("%s -> %s= %g %g\n",fromstr,tostr,*slope,*intercept);
#endif
  ut_free_system(unit_system);
  return (conv==NULL);
#else
  if(isout)
    fprintf(stderr,"ERROR430: lpjml compiled without udunits2, no conversion from %s to %s for variable %s in '%s' possible.\n",
            fromstr,tostr,var,filename);
  *slope=1;
  *intercept=0;
  return TRUE;
#endif
} /* of 'convertunits' */
