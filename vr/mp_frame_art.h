#pragma once
#include <D2RLPlugin/api.h>
#include "pcvr_identity.h"
namespace mpframeart {
using namespace D2RL;
inline constexpr char layout[]=R"json({"type":"Panel","name":"d2r-pcvr-vrcam/MultiplayerStone","fields":{"anchor":{"x":0.5,"y":0},"rect":{"x":-975,"y":140,"width":1950,"height":1650},"priority":9001,"consumeMouseClicks":false},"children":[{"type":"ClickCatcherWidget","name":"StoneCatcher","fields":{"fitToScreen":true}},{"type":"ImageWidget","name":"Stone","fields":{"filename":"Controller/Panel/MainPanelBG_Options","consumeMouseClicks":false}},{"type":"TextBoxWidget","name":"Heading","fields":{"rect":{"x":0,"y":45,"width":1950,"height":103},"style":{"fontColor":"$PanelTitleColor","pointSize":"$LargeFontSize","alignment":{"h":"center","v":"center"}},"text":"@d2rloader:D2RLoaderMultiplayerTitle","consumeMouseClicks":false}},{"type":"ButtonWidget","name":"StoneClose","fields":{"rect":{"x":1868,"y":8},"filename":"PANEL\\closebtn_4x","hoveredFrame":3,"onClickMessage":"D2RLoaderMultiplayerPanelMessage:Close","tooltipString":"@d2r:strClose","sound":"cursor_close_window_hd","acceptsEscKeyEverywhere":true}},{"type":"ButtonLegendWidget","name":"Legend","fields":{"rect":{"x":0,"y":1661,"width":1950,"height":103},"text":{"style":"$StyleButtonLegend"},"presets":[{"action":"back","description":"@d2r:Return"},{"action":"select","description":"@d2r:ControllerPromptSelectCharacter"}]}}]})json";
inline constexpr char optionsLayout[]=R"json({"type":"Panel","name":"d2r-pcvr-vrcam/OptionsStone","fields":{"anchor":{"x":0.5,"y":0},"rect":{"x":-975,"y":140,"width":1950,"height":1650},"priority":9001,"consumeMouseClicks":false},"children":[{"type":"ClickCatcherWidget","name":"StoneCatcher","fields":{"fitToScreen":true}},{"type":"ImageWidget","name":"Stone","fields":{"filename":"Controller/Panel/MainPanelBG_Options","consumeMouseClicks":false}},{"type":"TextBoxWidget","name":"Heading","fields":{"rect":{"x":0,"y":45,"width":1950,"height":103},"style":{"fontColor":"$PanelTitleColor","pointSize":"$LargeFontSize","alignment":{"h":"center","v":"center"}},"text":"Options","consumeMouseClicks":false}},{"type":"ButtonWidget","name":"StoneClose","fields":{"rect":{"x":1868,"y":8},"filename":"PANEL\\closebtn_4x","hoveredFrame":3,"onClickMessage":"SettingsPanelMessage:CheckChanges:Close","tooltipString":"@d2r:strClose","sound":"cursor_close_window_hd","acceptsEscKeyEverywhere":true}},{"type":"ButtonLegendWidget","name":"Legend","fields":{"rect":{"x":0,"y":1661,"width":1950,"height":103},"text":{"style":"$StyleButtonLegend"},"presets":[{"action":"back","description":"@d2r:Return"},{"action":"select","description":"@d2r:ControllerPromptSelectCharacter"}]}}]})json";
inline constexpr char gearLayout[]=R"json({"type":"Panel","name":"d2r-pcvr-vrcam/LoaderSettingsStone","fields":{"anchor":{"x":0.5,"y":0},"rect":{"x":-975,"y":140,"width":1950,"height":1650},"priority":9001,"consumeMouseClicks":false},"children":[{"type":"ClickCatcherWidget","name":"StoneCatcher","fields":{"fitToScreen":true}},{"type":"ImageWidget","name":"Stone","fields":{"filename":"Controller/Panel/MainPanelBG_Options","consumeMouseClicks":false}},{"type":"TextBoxWidget","name":"Heading","fields":{"rect":{"x":0,"y":45,"width":1950,"height":103},"style":{"fontColor":"$PanelTitleColor","pointSize":"$LargeFontSize","alignment":{"h":"center","v":"center"}},"text":"D2RLoader Settings","consumeMouseClicks":false}},{"type":"ButtonWidget","name":"StoneClose","fields":{"rect":{"x":1868,"y":8},"filename":"PANEL\\closebtn_4x","hoveredFrame":3,"onClickMessage":"D2RLoaderSettingsPanelMessage:CheckChanges:Close","tooltipString":"@d2r:strClose","sound":"cursor_close_window_hd","acceptsEscKeyEverywhere":true}},{"type":"ButtonLegendWidget","name":"Legend","fields":{"rect":{"x":0,"y":1661,"width":1950,"height":103},"text":{"style":"$StyleButtonLegend"},"presets":[{"action":"back","description":"@d2r:Return"},{"action":"select","description":"@d2r:ControllerPromptSelectCharacter"}]}}]})json";
struct Art {
 const char *id,*path,*fullName,*owner,*bytes; unsigned length;
 const PanelService* svc=nullptr;Panels::RegistrationHandle panel=0;bool busy=false;
 void Init(const PluginContext* c){
 const ResourceService* res=nullptr;panel=0;svc=nullptr;
 if(c->QueryService(&res)!=ServiceQueryResult::Success||!HasResourceServiceField(res,ResourceServiceRequiredSize)||!res->registerResource||c->QueryService(&svc)!=ServiceQueryResult::Success||!HasPanelServiceField(svc,PanelServiceRequiredSize)||!svc->registerPanel||!svc->getPanelInfo||!svc->openPanel||!svc->closePanel)return;
 Resources::ResourceRegistration r{};r.structSize=Resources::ResourceRegistrationSize;r.path=path;r.bytes=bytes;r.byteCount=length;Resources::RegistrationHandle h{};
 if(res->registerResource(c,&r,&h)!=Resources::Result::Success)return;
 Panels::PanelRegistration reg{};reg.structSize=Panels::PanelRegistrationSize;reg.localId=id;
 if(svc->registerPanel(c,&reg,&panel)!=Panels::Result::Success)panel=0;
}
inline void Sync(const PluginContext* c,const WidgetService* ws,bool want){
 if(!panel||!ws||busy)return;busy=true;struct Guard{bool& b;~Guard(){b=false;}}guard{busy};
 Panels::PanelInfo info{};info.structSize=sizeof info;
 if(svc->getPanelInfo(c,panel,&info)!=Panels::Result::Success)return;
 bool open=info.presentationState==Panels::PresentationState::Open;
 if(!want){if(open){Widgets::WidgetHandle parent{},back{};
   if(ws->findPanel(c,owner,&parent)==Widgets::Result::Success&&ws->findWidget(c,parent,"Background",&back)==Widgets::Result::Success)ws->setWidgetVisible(c,back,true);
   svc->closePanel(c,panel);}return;}
 if(!open&&svc->openPanel(c,panel)!=Panels::Result::Success)return;
 using H=Widgets::WidgetHandle;using R=Widgets::Result;H src{},stone{},orig{},bg{},anchor{},leaf{};
 if(ws->findPanel(c,fullName,&src)!=R::Success||ws->findWidget(c,src,"Stone",&stone)!=R::Success)return;
 if(ws->findPanel(c,owner,&orig)!=R::Success||ws->findWidget(c,orig,"Background",&bg)!=R::Success||ws->findWidget(c,bg,"Anchor",&anchor)!=R::Success)return;
 // Replace only the backdrop branch, and only once its input replacements exist.
 for(auto name:{"StoneCatcher","StoneClose","Heading","Legend"})if(ws->findWidget(c,src,name,&leaf)!=R::Success)return;
 ws->setWidgetVisible(c,bg,false);
}
};
inline Art mp{"MultiplayerStone","data/global/ui/layouts/" D2RPCVR_PLUGIN_ID "/MultiplayerStonehd.json",D2RPCVR_PLUGIN_ID "/MultiplayerStone","D2RLoaderMultiplayerPanel",layout,sizeof(layout)-1};
inline Art options{"OptionsStone","data/global/ui/layouts/" D2RPCVR_PLUGIN_ID "/OptionsStonehd.json",D2RPCVR_PLUGIN_ID "/OptionsStone","SettingsPanel",optionsLayout,sizeof(optionsLayout)-1};
inline Art gear{"LoaderSettingsStone","data/global/ui/layouts/" D2RPCVR_PLUGIN_ID "/LoaderSettingsStonehd.json",D2RPCVR_PLUGIN_ID "/LoaderSettingsStone","D2RLoaderSettingsPanel",gearLayout,sizeof(gearLayout)-1};
inline void Init(const PluginContext* c){mp.Init(c);options.Init(c);gear.Init(c);}
}
