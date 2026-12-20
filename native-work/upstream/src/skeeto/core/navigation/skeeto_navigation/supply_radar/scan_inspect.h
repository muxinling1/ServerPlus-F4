#pragma once
#include "navigation/skeeto_navigation/supply_radar/scan_profile.h"
// Included after Candidate and the existing Class/model/map helpers.
template<class Filter>static bool InspectFor(int index,Candidate& out,Filter enabled,bool mapMetadata,bool radarDetails,ClientClass* knownActiveClass=nullptr){
    bool dormant=false;auto cls=knownActiveClass?knownActiveClass:Class(index,dormant);
    if(!cls||dormant){return false;}
    auto profile=scan_profile::Find(cls);if(!profile)return false;
    bool spawn=(profile->flags&scan_profile::Spawn)!=0,upgrade=(profile->flags&scan_profile::Upgrade)!=0;
    bool displayItem=mapMetadata&&(profile->flags&scan_profile::Display)&&supplyHints.buttonDisplays;
    bool physics=(profile->flags&scan_profile::Physics)&&stockModels.object&&
        (enabled(items::Label::GasCan)||enabled(items::Label::Fireworks)||
         enabled(items::Label::Cola)||enabled(items::Label::Gnome));
    items::Label label=profile->label;
    if(label==items::Label::None&&!spawn&&!upgrade&&!displayItem&&!physics)return false;
    // Decide class-only eligibility before resolving the live render entity.
    if(upgrade&&!(enabled(items::Label::Laser)||
                  enabled(items::Label::ExplosiveAmmo)||
                  enabled(items::Label::IncendiaryAmmo)))return false;
    if(!spawn&&!upgrade&&!displayItem&&!physics&&!enabled(label))return false;
    void* e=Entity(index);scan_profile::Reader reader{e};
    unsigned owner=~0u,weaponOwner=~0u,parent=~0u;int effects=32;short model=0;Vec p{};bool modelRead=false,parentRead=false;
    if(spawn){int id=0;if(!reader.Read(*profile,scan_profile::WeaponId,"m_weaponID",id)){return false;}label=items::WeaponLabel(id);}
    if(physics){
        modelRead=reader.Read(*profile,scan_profile::Model,"m_nModelIndex",model);
        if(!modelRead||!items::ValidModel(model))return false;
        label=PhysicsLabel(model);if(label==items::Label::None)return false;
    }
    if(displayItem){parentRead=reader.Read(*profile,scan_profile::Parent,"moveparent",parent);if(!parentRead)return false;label=MapDisplayLabel(e,cls,parent);if(label==items::Label::None)return false;}
    if(!upgrade&&(spawn||displayItem||physics)&&!enabled(label))return false;
    if(!reader.Read(*profile,scan_profile::Owner,"m_hOwnerEntity",owner)||!reader.Read(*profile,scan_profile::Effects,"m_fEffects",effects)||
       (!modelRead&&!reader.Read(*profile,scan_profile::Model,"m_nModelIndex",model))){return false;}
    reader.Read(*profile,scan_profile::WeaponOwner,"m_hOwner",weaponOwner);
    if(!items::Available(owner,weaponOwner,effects,model)){return false;}
    if(!parentRead&&(upgrade||radarDetails))parentRead=reader.Read(*profile,scan_profile::Parent,"moveparent",parent);
    
    if(!WorldPosition(e,p)||!radar_nav::Position(p)){return false;}
    if(upgrade){
        label=UpgradeLabel(model);
        if(label==items::Label::None&&mapMetadata&&enabled(items::Label::Laser)&&
           parentRead&&(parent==0||parent==~0u)&&supplyHints.FixedLaser(p))label=items::Label::Laser;
        if(!enabled(label))return false;
    }
    
    out={index,e,cls,label,p,0,displayItem||(radarDetails&&mapMetadata&&parentRead&&MapUnlimited(e,cls,label,spawn,parent)),true,
         radarDetails&&entitySerialReady?EntitySerialKey(entities,index,e):0u};
    return true;
}

static bool Inspect(int index,Candidate& out){
    return InspectFor(index,out,options::Enabled,options::values[options::MapMetadata]!=0,true);
}
