/**************************************************************************************/
/**                                                                                \n**/
/**                     p  f  t  .  h                                              \n**/
/**                                                                                \n**/
/**     C implementation of LPJmL                                                  \n**/
/**                                                                                \n**/
/**     Declaration of plant functional type (PFT) datatype                        \n**/
/**                                                                                \n**/
/** (C) Potsdam Institute for Climate Impact Research (PIK), see COPYRIGHT file    \n**/
/** authors, and contributors see AUTHORS file                                     \n**/
/** This file is part of LPJmL and licensed under GNU AGPL Version 3               \n**/
/** or later. See LICENSE file or go to http://www.gnu.org/licenses/               \n**/
/** Contact: https://github.com/PIK-LPJmL/LPJmL                                    \n**/
/**                                                                                \n**/
/**************************************************************************************/

#ifndef PFT_H /* Already included? */
#define PFT_H

#include "pftpar.h"

/* Definition of constants */

#define NO_WDF -9
#define PREC_MAX 1e38
#define LAMBDA_OPT 0.8  /* optimal Ci/Ca ratio */
#define NHSG 4 /* number of hydrological soil groups */
#define CCpDM 0.4763 /*leaf carbon content per dry mass  Kattge et al. 2011*/

/* Definitions of datatypes */

typedef struct
{
  Real char_moist_factor;
  Real char_alpha_fuel;    /**< parameter to calculate fuel moisture */
  Real char_dens_fuel_ave; /**< average fbd */
  Real cf;
  Real daily_litter_moist; /**< fuel moisture */
  Real deadfuel_consum[NFUELCLASS+1];
  Real ignition_rate;
  Real moist_1hr;
  Real moist_10_100hr;
  Real mw_weight;
  Real CME;
  Real fi;            /**< combined Rothermel (1972) fuel weighting factor */
  Real f[NFUELCLASS]; /**< Rothermel fuel weighting factor (by fuel class) */
  Real g[NFUELCLASS]; /**< Albini (1976)fuel weighting factor (by fuel class) */
  Real w[NFUELCLASS]; /**< fuel weight (0...1) (by fuel class) */
  Real M[NFUELCLASS]; /**< fuel moisture content (by fuel class) */
  Real char_sigma;
} Fuel;

typedef struct
{
  Real disturb;
  Real non_combust;
  Real pot_fc_lg_c3; /**< Biomass of C3 grass in g/m2 */
  Real pot_fc_lg_c4; /**< Biomass of C4 grass in g/m2 */
  Real CME;
  Real char_moisture;
  Real fi;   /**< combined Rothermel (1972) fuel weighting factor */
  Real f[2]; /**< Rothermel fuel weighting factor (by fuel class) */
  Real g[2]; /**< Albini (1976)fuel weighting factor (by fuel class) */
  Real w[2]; /**< fuel weight (0...1) (by fuel class) */
  Real M[2]; /**< fuel moisture content (by fuel class) */
} Livefuel;

/* References
 *
 * Albini, F. A.: Computer-based models of wildland fire behavior: a user's manual, Tech. rep., USDA Forest Service, Intermountain Forest and Range Experiment Station, Ogden, UT, https://www.frames.gov/documents/behaveplus/publications/Albini_1976_FIREMOD_ocr.pdf, 1976.

 * Rothermel, R. C.: A Mathematical Model for Predicting Fire Spread in Wildland Fuels, Intermountain Forest and Range Experiment Station, Forest Service, US Department of Agriculture, https://www.fs.usda.gov/rm/pubs_int/int_rp115.pdf (last access: 21 March 2025), 1972.
 *
*/

typedef struct
{
  Real low;  /**< lower tolerance limits */
  Real high; /**< upper tolerance limits */
} Limit;

typedef struct
{
  Real low;    /**< lower CN ratio  */
  Real median; /**< median CN ratio  */
  Real high;   /**< upper CN ratio  */
} Cnratio;

typedef struct
{
  Real tmin;  /**< daily cold-temperature limiting function value for phenology */
  Real tmax;  /**< daily heat-stress limiting function value for phenology */
  Real light; /**< daily light limiting function value for phenology */
  Real wscal; /**< daily water limiting function value for phenology */
} Phenology;  /* new phenology */

typedef struct
{
  Real sl;   /**< steepness of the response function */
  Real base; /**< half-value value at which the function is 0.5 */
  Real tau;  /**< rate of change of function to actual value */
} Phen_param;

typedef struct
{
  Real vmax; /**< maximum uptake capacity per unit fine root mass (g N kg-1 C d-1) */
  Real kmin; /**< Rate of uptake not associated with Michaelis-Menten kinetics (unitless) */
  Real Km;   /**< Michaelis-Menten constant for uptake (g N kg-1 C d-1) */
} Nuptake_param;

typedef struct
{
  Real dry;       /**< irrigation threshold for dry conditions (0..1) */
  Real humid;     /**< irrigation threshold for humid conditions (0..1) */
} Irrig_threshold;

typedef struct Pft
{
  const struct Pftpar
  {
    int id;                     /**< unique PFT identifier */
    int type;                   /**< type --> whether CROP or TREE or GRASS*/
    Bool peatland;               /**< peatland_pft --> NOPEATLAND, PEATLAND */
    int cultivation_type;       /**< cultivation_type----> NONE, BIOMASS, ANNUAL_CROP*/
    Bool nfixing;               /**< PFT can fix N (TRUE/FALSE) */
    char *name;                 /**< Pft name */
    Real cn[NHSG];              /**< pft specific curve number for each hydr. soil group */
    Real beta_root;             /**< root distribution parameter */
    Real rootdist[LASTLAYER];   /**< fraction of roots in upper soil layer par1*/
    Real minwscal;              /**< water scalar value at which leaves shed by
                                   drought deciduous PFT par3 */
    Real gmin;                  /**< canopy conductance component (4) */
    Real respcoeff;             /**< maintenance respiration coefficient (5) */
    Real nmax;                  /**< maximum foliar N content (mg/g) (7) */
    Real resist;                /**< fire resistance index (8) */
    Real longevity;             /**< leaf longevity (10) */
    Real lmro_ratio;            /**< leaf to root ratio under non-water stressed
                                   conditions (18) */
    Real lmro_offset;           /**< leaf to root ratio offsetfraction under water/nitrogen stressed
                                   conditions  */
    Real ramp;                  /**< number of GDDs to attain full leaf cover
                                   (par19) */
    Real gdd5min;               /**< PFT-specific minimum GDD(30) */
    Real twmax;                 /**< (31) */
    Real twmax_daily;           /**< (31) */
    Real gddbase;               /**< GDD base  (33) */
    Real min_temprange;         /**<  (34) */
    Real emax;                  /**< emax (mm/day)(35) */
    Real intc;                  /**< Interception storage parameter (36) */
    Real alphaa;                /**< alphaa, fraction of PAR assimilated at ecosystem level, relative to leaf level */
    Real albedo_leaf;           /**< albedo of green leaves*/
    Real albedo_stem;           /**< albedo of stems */
    Real albedo_litter;         /**< albedo of litter */
    Real snowcanopyfrac;        /**< maximum snow coverage in the canopy (with leaves) */
    Real lightextcoeff;         /**< light extinction coeffcient in Lamber-Beer relation */
    Phen_param tmin;            /**< minimum temperature response function */
    Phen_param tmax;            /**< maximum temperature response function */
    Phen_param light;           /**< lightresponse function */
    Phen_param wscal;           /**< water availibity response function */
    Real mort_max;              /**< asymptotic maximum mortality rate (1/year) */
    Real lai_sapl;
    int phenology;              /**< par17 */
    int path;                   /**< par2 */
    Real sla;                   /**< specific leaf area (m2/gC) */
    Real k1,k2,k3;
    Real soc_k;                 /**< shape-factor for vertical distribution function of soil organic carbon, following Jobbagy et al. 2000*/
    Limit temp_co2;             /**< temperature limit for CO2 uptake (24,27) */
    Limit temp_photos;          /**< range of temperature optimum for photosynthesis (25,26) */
    Real b;                     /**< leaf respiration as fraction of vmax */
    Limit temp;                 /**< bioclimatic limits (28,29) */
    Real aprec_min;             /**< minimum annual precipitation (mm) */
    Real flam;
    Traitpar k_litter10;
    Nuptake_param NO3_up;       /**< NO3 uptake parameters */
    Nuptake_param NH4_up;       /**< NH4 uptake parameters */
    Real knstore;
    Real fn_turnover;           /**< fraction of N not recovered before turnover */
    Cnratio ncleaf;             /**< minimum, median, maximum leaf foliage N concentration */
    Limit temp_bnf_lim;
    Limit temp_bnf_opt;
    Limit swc_bnf;
    Real phi_bnf[2];
    Real nfixpot;               /**< maximum N fixation potential (gN/m2/day) */
    Real maxbnfcost;            /**< maximum cost for N fixation (gC/m2/day) */
    Real bnf_cost;              /**< cost for N fixation (gC/gN) */
    Real fnpp_nrecovery;         /**< NPP fraction for N recovery from leaf turnover (-) */
    Real windspeed;             /**< windspeed dampening */
    Real roughness;             /**< roughness length */
    Real inun_thres;            /**< inund_height: max WTP tolerated [m]*/
    Real inun_dur;              /**< max days of inundation tolerated */
    Real alpha_e;               /**< ebullition suppression factor  */
    Real alpha_fuelp;           /**< fire danger parameter */
    Real vpd_par;               /**< scaling factor for VPD fire danger index  */
    Real fuelbulkdensity;       /**< fuel bulk density*/
    Tracegas emissionfactor;    /**< trace gas emission factors */
    Irrig_threshold irrig_threshold; /**< threshold for irrigation */
    void *data;                 /**< pointer for PFT specific extensions */

    /* list of pointers for PFT specific functions */
    /* (Virtual functions in C++)                  */

    void (*newpft)(struct Pft *,int,int,const Config *);
    void (*init)(struct Pft *);
    Real (*wdf)(struct Pft *,Real,Real);
    Real (*npp)(struct Pft*,Real,Real,Real,const Config *);
    Real (*fpar) (const struct Pft*);
    void (*snow_canopy) (struct Pft*, Real, Real);
    Real (*alphaa_manage) (const struct Pft*,int);
    void (*leaf_phenology)(struct Pft *,Real,int,Bool,const Config *);
    void (*albedo_pft) (struct Pft *, Real, Real);
    Bool (*fwrite)(Bstruct,const struct Pft *);
    Bool (*fread)(Bstruct,struct Pft *,Bool);
    void (*fprint)(FILE *,const struct Pft *);
    void (*litter_update)(Litter *,struct Pft *,Real,const Config *);
    Stocks (*establishment)(struct Pft *,Real,Real,int);
    Stocks (*fire)(struct Pft *,Real *);
    Real (*actual_lai)(const struct Pft *);
    Real (*lai)(const struct Pft *);
    void (*adjust)(Litter *,struct Pft *,Real,Real,const Config *);
    void (*reduce)(Litter *,struct Pft *,Real,const Config *);
    void (*free)(struct Pft *);
    Real (*vegc_sum)(const struct Pft *);
    Real (*leafc)(const struct Pft *);
    Real (*vegn_sum)(const struct Pft *);
    Real (*agb)(const struct Pft *);
    void (*mix_veg)(struct Pft *,Real);
    Bool(*mix_veg_stock)(struct Pft *, struct Pft *, Real, Real,const Config *);
    void (*fprintpar)(FILE *,const struct Pftpar *,const Config *);
    //void (*output_daily)(Daily_outputs *,const struct Pft *);
    void (*turnover_monthly)(Litter *,struct Pft *,const Config *);
    void (*turnover_daily)(Litter *,struct Pft *,Real,int,Bool,const Config *);
    Stocks (*livefuel_consumption)(Litter *,struct Pft *,const Fuel *,
                                   Livefuel *,Bool *,Real,Real,const Config *);
    Bool (*annual)(Stand *,struct Pft *,Real *,Bool,const Config *);
    Real (*nuptake)(struct Pft *,Real *,Real *,int,int,const Config *);
    Real (*ndemand)(const struct Pft *,Real *,Real,Real);
    Real (*vmaxlimit)(const struct Pft *,Real);
    void (*copy)(struct Pft *, const struct Pft *);
    void (*getb)(struct Pft *,Real);
  } *par;                /**< PFT parameters */
  Real fpc;              /**< foliar projective cover (FPC) under full leaf
                            cover as fraction of modelled area */
  Real albedo;           /**< albedo of the entire PFT (mix of green leaves, branches and snow albedo) */
  Real snowcover;        /**< snow cover of leaves */
  Real fapar;            /**< green fraction of absorbed photosythetic active radiation */
  Real nind;             /**< individual density (indiv/m2) */
  Real gdd;              /**< current-year growing degree days */
  Stocks bm_inc;         /**< annual biomass increment (gC/m2) */
  Real wscal;            /**< mean daily water scalar (among leaf-on days) */
  Real wscal_mean;
  Real phen,aphen;
  Real vmax;
  Real b;                /**< leaf respiration as fraction of vmax acclimated to mean temperature in vegetative period */
  Real nleaf;            /**< nitrogen in leaf (gN/m2) */
  Real vscal;            /**< nitrogen stress scaling factor for allocation, used as mean for trees and grasses, initialized daily for crops */
  Real nlimit;
  Real inun_stress;
  int inun_count;
  Real npp_bnf;
  Real npp_nrecovery; /**< N recovery from leaf turnover */
#ifdef DAILY_ESTABLISHMENT
  Bool established;
#endif
  Phenology phen_gsi;    /**< new phenology variables */
  Stocks establish;      /**< establishment */
  int litter;            /**< index of above-ground litter pool */
  Stand *stand;          /**< pointer to stand */
  void *data;            /**< pointer for PFT specific extensions */
} Pft;

typedef struct Pftpar Pftpar;


/* Defines a pointer to a function that takes a pointer to FILE, Pftpar
 * and a char and returns a Bool.
 * This construction is necessary to make a function return a function
 * pointer.
 */

extern char *phenology[];
extern char *cultivation_type[];
extern char *path[];

/* Declaration of functions */

extern void newpft(Pft *,Stand *,const Pftpar *,int,int,const Config *);
extern void freepft(Pft *);
extern void freepftpar(Pftpar [],int);
extern Real temp_stress(const Pftpar *,Real,Real);
extern Real photosynthesis(Real *,Real *,Real *,int,Real,Real,Real,Real,Real,Real,Real,Bool);
extern Bool survive(const Pftpar *,const Climbuf *);
extern Real interception(Real *,const Pft *,Real,Real);
extern void initgdd(Real [],int);
extern void updategdd(Real [],const Pftpar [],int,Real);
extern Real gp(Pft *,Real,Real,Real,Real);
extern Bool fwritepft(Bstruct,const Pft *);
extern void fprintpft(FILE *,const Pft *);
extern Bool freadpft(Bstruct,Stand *,Pft *,const Pftpar[],int,Bool);
extern void noinit(Pft *);
extern Stocks nofire(Pft *,Real *);
extern Real nowdf(Pft *,Real,Real);
extern void noadjust(Litter *,Pft *,Real,Real,const Config *);
extern void nomix_veg(Pft *,Real);
extern void nomix_veg_carbon(Pft *,Real);
extern Bool establish(Real, const Pftpar *, const Climbuf *, Bool);
extern Stocks noestablishment(Pft *,Real,Real,int);
extern Bool fscanlimit(LPJfile *,Limit *,const char *,Verbosity);
extern Bool fscancnratio(LPJfile *,Cnratio *,const char *,Verbosity);
extern Bool fscanemissionfactor(LPJfile *,Tracegas *,const char *,Verbosity);
extern Bool fscanphenparam(LPJfile *,Phen_param *,const char *,Verbosity);
extern Bool fscannuptakepar(LPJfile *,Nuptake_param *,const char *,Verbosity);
extern Real fire_sum(const Litter *,Real);
extern void output_daily(const Pft *,Real,Real,const Config *);
extern void equilsoil(Soil *, int, const Pftpar [],Bool,Bool,Real);
extern void noturnover_monthly(Litter *,Pft *,const Config *);
extern char **createpftnames(int,int,int,const Config *);
extern void freepftnames(char **,int,int,int,const Config *);
extern int getnculttype(const Pftpar [],int,int);
extern int getngrassnat(const Pftpar [],int);
extern void copypft(Pft *, const Pft *);
extern void phenology_gsi(Pft *, Real, Real, int,Bool,Real,const Config *);
extern Real nitrogen_stress(Pft *,Real,Real,int,int,const Config *);
extern Real f_lai(Real);
extern int findpftname(const char *,const Pftpar[],int);
extern Bool findcftmap(const char *,const Pftpar[],const int[],int);
extern void fprintpftnames(FILE *,const Pftpar[],int);
extern Real npp_contr_biol_n_fixation(Pft *,Soil *,Real,const Config *);
extern void getb(Pft *,Real);
extern Limit *getlimitarrayfromjson(const char *,int *,const char *,Verbosity);
extern int *getintarrayfromjson(const char *,int *,const char *,Verbosity);
extern int *getpftmap(const Map *,const char *,int,const Config *);
extern int *defaultpftmap(const char *,int,const Config *);

/* needed for IMAGE, but can also be used otherwise */

extern Stocks timber_burn(const Pft *, Real,Litter *,Real,const Config *);
#if defined(IMAGE) && defined(COUPLED)
extern Stocks timber_harvest(Pft *,Soil *,Pool *,Poolpar,Real,Real,Real *,Stocks *,const Config *,Real, Real[] );
#else
extern Stocks timber_harvest(Pft *,Soil *,Poolpar,Real,Real,Real *,Stocks *,const Config *);
#endif

/* Definition of macros */

#define isphoto(tstress) (tstress>=1e-2)
#define getpftpar(pft,val) (pft)->par->val
#define newgdd(npft) newvec(Real,npft)

/*
 * The following macros allow to call the PFT specific functions like virtual
 * functions in C++
 */

#define fpar(pft) pft->par->fpar(pft)
#define turnover_monthly(litter,pft,config) pft->par->turnover_monthly(litter,pft,config)
#define turnover_daily(litter,pft,temp,day,isdaily,config) pft->par->turnover_daily(litter,pft,temp,day,isdaily,config)
#define alphaa(pft,lai_opt) pft->par->alphaa_manage(pft,lai_opt)
#define npp(pft,gtemp_air,gtemp_soil,assim,config) pft->par->npp(pft,gtemp_air,gtemp_soil,assim,config)
#define leaf_phenology(pft,temp,day,isdaily,config) pft->par->leaf_phenology(pft,temp,day,isdaily,config)
#define litter_update(litter,pft,frac,config) pft->par->litter_update(litter,pft,frac,config)
#define fire(pft,fireprob) pft->par->fire(pft,fireprob)
#define actual_lai(pft) pft->par->actual_lai(pft)
#define lai(pft) pft->par->lai(pft)
#define init(pft) pft->par->init(pft)
#define vegc_sum(pft) pft->par->vegc_sum(pft)
#define leafc(pft) pft->par->leafc(pft)
#define vegn_sum(pft) pft->par->vegn_sum(pft)
#define agb(pft) pft->par->agb(pft)
#define mix_veg(pft,scaler) pft->par->mix_veg(pft,scaler)
#define mix_veg_stock(pft1,pft2,frac1,frac2,config) pft->par->mix_veg_stock(pft1,pft2,frac1,frac2,config)
#define adjust(litter,pft,fpc,fpc_max,config) pft->par->adjust(litter,pft,fpc,fpc_max,config)
#define reduce(litter,pft,fpc,config) pft->par->reduce(litter,pft,fpc,config)
#define wdf(pft,demand,supply) pft->par->wdf(pft,demand,supply)
#define establishment(pft,fpc_total,fpc,n_est) pft->par->establishment(pft,fpc_total,fpc,n_est)
#define annualpft(stand,pft,fpc_inc,isdaily,config) pft->par->annual(stand,pft,fpc_inc,isdaily,config)
#define albedo_pft(pft,snowheight,snowfraction) pft->par->albedo_pft(pft,snowheight,snowfraction)
#define nuptake(pft,n_plant_demand,ndemand_leaf,npft,ncft,config) pft->par->nuptake(pft,n_plant_demand,ndemand_leaf,npft,ncft,config)
#define ndemand(pft,nleaf,vcmax,temp) pft->par->ndemand(pft,nleaf,vcmax,temp)
#define vmaxlimit(pft,temp) pft->par->vmaxlimit(pft,temp)

#ifdef NRECOVERY_COST
#define nrecover_price(leafN,leafC,sla) (0.01/((leafN)/((leafC) * (sla))))
#endif

#endif
