#include "lpj.h"
#include "support_fail_stub.h"

void fail(int errcode, Bool stop, Bool core, const char *msg, ...)
{

}

Bool ispftinstand(const Pftlist *pftlist,int id)
{
  return 0;
}


/* These fixtures contain no rice PFTs, so normal drainage is enabled. */
Bool rice_isdrainage(const Stand *stand,const Config *config)
{
  return TRUE;
}
