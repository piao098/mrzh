#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace mrzh {
// Experimental causal IMM. One bank per axis, position in pixels, time in ms.
// A rapid vertical manoeuvre need not interrupt smooth horizontal travel.
class ImmAxis {
  struct State { double x{},v{},xx{},xv{},vv{}; };
  using Weights=std::array<double,4>;
  std::array<State,4> bank_{};
  Weights weights_{};
  State entering(int i,int j) const{
    State s=bank_[i];
    // Reflect velocity and its cross-covariance only on entry to reversal.
    if(j==3 && i!=3){s.v=-s.v;s.xv=-s.xv;}
    return s;
  }
 public:
  struct Estimate { double lead; Weights weights; };
  Estimate update(double z,double dt,double horizon,bool reversal){
    const int modes=reversal?4:3;
    constexpr double noise=9.; // measurement variance in pixels squared
    if(dt<=0 || dt>48){
      bank_.fill({z,0,noise,0,1});
      weights_={.4,.4,.2,0};
      return {0,weights_};
    }
    // Stop, cruise, manoeuvre, reversal. Dwell times are expressed in ms.
    constexpr double dwell[]={120,160,38,22};
    constexpr double exits[][4]={{0,.45,.55,0},{.35,0,.4,.25},
                                  {.3,.55,0,.15},{.25,.6,.15,0}};
    constexpr double basic[][4]={{0,.45,.55,0},{.45,0,.55,0},{.35,.65,0,0}};
    const auto transition=reversal?exits:basic;
    double joint[4][4]{};
    Weights prior{};
    for(int i=0;i<modes;++i){
      const double stay=std::exp(-dt/dwell[i]);
      for(int j=0;j<modes;++j){
        joint[i][j]=weights_[i]*(i==j?stay:(1-stay)*transition[i][j]);
        prior[j]+=joint[i][j];
      }
    }
    std::array<State,4> next{};
    Weights logp{};
    for(int j=0;j<modes;++j){
      State s;
      for(int i=0;i<modes;++i){
        const auto src=entering(i,j);
        const double w=joint[i][j]/prior[j];
        s.x+=w*src.x;
        s.v+=w*src.v;
      }
      // Mix the covariance as well as the mean, including between-model spread.
      for(int i=0;i<modes;++i){
        const auto src=entering(i,j);
        const double w=joint[i][j]/prior[j],dx=src.x-s.x,dv=src.v-s.v;
        s.xx+=w*(src.xx+dx*dx);
        s.xv+=w*(src.xv+dx*dv);
        s.vv+=w*(src.vv+dv*dv);
      }
      const double decay=j==0?std::exp(-dt/4.):1.;
      const double travel=j==0?4.*(1.-decay):dt;
      // Acceleration uncertainty permits a sudden reversal without assuming
      // that every observation during the turn must reverse velocity again.
      constexpr double sigma[]={.008,.009,.085,.025};
      const double q=std::pow(sigma[j]*dt,2);
      const double xx=s.xx+2*travel*s.xv+travel*travel*s.vv+.25*dt*dt*q;
      const double xv=decay*(s.xv+travel*s.vv)+.5*dt*q;
      const double vv=decay*decay*s.vv+q;
      const double variance=xx+noise,residual=z-s.x-travel*s.v;
      next[j]={z-noise*residual/variance,decay*s.v+xv*residual/variance,
               noise*xx/variance,noise*xv/variance,vv-xv*xv/variance};
      logp[j]=std::log(prior[j])-.5*(std::log(variance)+residual*residual/variance);
    }
    bank_=next;
    const double peak=*std::max_element(logp.begin(),logp.begin()+modes);
    double total=0,lead=0;
    for(int j=0;j<modes;++j)total+=weights_[j]=std::max(1e-12,std::exp(logp[j]-peak));
    // A volatile change is evidence of movement but not of prolonged cruise.
    const double ahead[]={4.*(1-std::exp(-horizon/4.)),horizon,16.*(1-std::exp(-horizon/16.)),horizon};
    for(int j=0;j<modes;++j){
      weights_[j]/=total;
      lead+=weights_[j]*(bank_[j].x-z+ahead[j]*bank_[j].v);
    }
    return {std::clamp(lead,-40.,40.),weights_};
  }
};
}
