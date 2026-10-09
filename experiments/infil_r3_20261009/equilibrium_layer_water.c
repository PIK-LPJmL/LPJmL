
/* Layer-local equilibrium water content [m3/m3]; depths in mm. */
static Real equilibrium_layer_water(const Soil *soil,int l,Real zwt)
{
  Real top=(l==0) ? 0.0 : layerbound[l-1];
  Real bottom=layerbound[l];
  Real thickness=bottom-top;
  Real porosity=soil->wsat[l];
  Real psi=soil->psi_sat[l];
  Real r=1.0-1.0/soil->b[l];
  Real d_top,d_bottom,log_ratio,unsat_water,sat_water;
  if(zwt<=top)
    return porosity;
  d_top=zwt-top;
  d_bottom=max(0.0,zwt-bottom);
  log_ratio=log1p((d_top-d_bottom)/(psi+d_bottom));
  if(fabs(r)<1e-8)
    unsat_water=porosity*psi*log_ratio;
  else
    unsat_water=porosity*psi*exp(r*log1p(d_bottom/psi))*expm1(r*log_ratio)/r;
  sat_water=porosity*max(0.0,bottom-zwt);
  return max(0.0,min(porosity,(unsat_water+sat_water)/thickness));
}
