/* Read-only isolated observer. Water is in stand mm; weighted totals are cell mm. */
static unsigned long long r13_calls=0,r13_event_calls=0,r13_last_event_call=0;
static double r13_initial_wa=0;
static struct {
  unsigned long long entries,above_epsilon,above_1e6,positive_transfers,negative_transfers;
  double excess,weighted_excess,maximum_excess,transferred,weighted_transferred,maximum_transfer;
} r13_layers[NSOILLAYER];
static void r13_finish(void)
{
  int l;
  fprintf(stderr,"R13_INITIAL_WA %.17g\n",r13_initial_wa);
  fprintf(stderr,"R13_CALLS %llu %llu\n",r13_calls,r13_event_calls);
  for(l=0;l<NSOILLAYER;l++)
    fprintf(stderr,"R13_LAYER %d %llu %llu %llu %llu %llu %.17g %.17g %.17g %.17g %.17g %.17g\n",l,
      r13_layers[l].entries,r13_layers[l].above_epsilon,r13_layers[l].above_1e6,
      r13_layers[l].positive_transfers,r13_layers[l].negative_transfers,
      r13_layers[l].excess,r13_layers[l].weighted_excess,r13_layers[l].maximum_excess,
      r13_layers[l].transferred,r13_layers[l].weighted_transferred,r13_layers[l].maximum_transfer);
}
static void r13_begin(double initial_wa)
{
  if(r13_calls==0) {r13_initial_wa=initial_wa;atexit(r13_finish);}
  r13_calls++;
}
static void r13_excess(int l,double amount,double fraction)
{
  if(r13_last_event_call!=r13_calls) {r13_event_calls++;r13_last_event_call=r13_calls;}
  if(amount>epsilon) fprintf(stderr,"R13_SAMPLE %llu %d %.17g %.17g\n",r13_calls,l,amount,fraction);
  r13_layers[l].entries++;
  r13_layers[l].above_epsilon+=(amount>epsilon);
  r13_layers[l].above_1e6+=(amount>1e-6);
  r13_layers[l].excess+=amount;
  r13_layers[l].weighted_excess+=amount*fraction;
  if(amount>r13_layers[l].maximum_excess) r13_layers[l].maximum_excess=amount;
}
static void r13_transfer(int l,double amount,double fraction)
{
  r13_layers[l].positive_transfers+=(amount>0);
  r13_layers[l].negative_transfers+=(amount<0);
  r13_layers[l].transferred+=amount;
  r13_layers[l].weighted_transferred+=amount*fraction;
  if(amount>r13_layers[l].maximum_transfer) r13_layers[l].maximum_transfer=amount;
}
