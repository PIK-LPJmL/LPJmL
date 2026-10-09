  //  If water table is below soil column calculate zq for the last layer
  wtable_use=max(soil->wtable,0);
  if(soil->wtable > layerbound[BOTTOMLAYER])
  {
    if (soil->wtable==layerbound[lwt] || (soil->wtable-layerbound[lwt])<epsilon)
      vol_eq=soil->wsat[lwt];
    else
    {
      tempi=1;
      temp0=pow(((soil->psi_sat[lwt]+soil->wtable-layerbound[lwt])/soil->psi_sat[lwt]),(1-1/soil->b[lwt]));
      vol_eq=-soil->psi_sat[lwt]*soil->wsat[lwt]/(1-1/soil->b[lwt])/(soil->wtable-layerbound[lwt])*(tempi-temp0);
      vol_eq=max(vol_eq,0.0);
      vol_eq=min(soil->wsat[lwt],vol_eq);
    }
  }
  else
  {
    if (soil->wtable==layerbound[lwt] || (soil->wtable-layerbound[lwt])<epsilon || soil->wtable<0)                          //(soil->psi_sat[lwt]+soil->wtable-layerbound[lwt])<epsilon || soil->wtable<0)
    {
      vol_eq = soil->wsat[lwt];
    }
    else if (lwt==0)
    {
      temp0 =pow(((soil->psi_sat[lwt]+wtable_use-layerbound[lwt])/soil->psi_sat[lwt]),(1-1/soil->b[lwt]));
      tempi = 1;
      voleq1 = -soil->psi_sat[lwt]*soil->wsat[lwt]/(1-1/soil->b[lwt])/(wtable_use-layerbound[lwt])*(tempi-temp0);
      vol_eq = (voleq1*(wtable_use) + soil->wsat[lwt]*(layerbound[lwt]-wtable_use))/soildepth[lwt];
      vol_eq = min(soil->wsat[lwt],vol_eq);
      vol_eq = max(vol_eq,0);
    }
    else if (soil->wtable<layerbound[lwt] && soil->wtable>layerbound[lwt-1])
    {
      temp0=pow(((soil->psi_sat[lwt]+soil->wtable-layerbound[lwt-1])/soil->psi_sat[lwt]),(1-1/soil->b[lwt]));
      tempi= 1.0;
      voleq1= -soil->psi_sat[lwt]*soil->wsat[lwt]/(1-1/soil->b[lwt])/(soil->wtable-layerbound[lwt-1])*(tempi-temp0);
      vol_eq = (voleq1*(soil->wtable-layerbound[lwt-1]) + soil->wsat[lwt]*(layerbound[lwt]-soil->wtable))/soildepth[lwt];
      vol_eq = min(soil->wsat[lwt],vol_eq);
      vol_eq = max(vol_eq,0);
    }
    else
    {
      tempi =pow(((soil->psi_sat[lwt]+soil->wtable-layerbound[lwt])/soil->psi_sat[lwt]),(1-1/soil->b[lwt]));
      temp0 = pow(((soil->psi_sat[lwt-1]+soil->wtable-layerbound[lwt-1])/soil->psi_sat[lwt-1]),(1-1/soil->b[lwt-1]));
      vol_eq = -soil->psi_sat[lwt]*soil->wsat[lwt]/(1-1/soil->b[lwt])/(layerbound[lwt]-layerbound[lwt-1])*(tempi-temp0);
      vol_eq = max(vol_eq,0.0);
      vol_eq = min(soil->wsat[lwt],vol_eq);
    }
  }
