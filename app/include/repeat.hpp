#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <windows.h>
#include "feedback.hpp"

namespace mrzh {
// The physical key supplies the first press and the final release. A short
// press is never synthesized; only a confirmed hold enters repeat mode.
class RepeatKeys {
  using Millis=std::uint64_t;
  struct Key {
    int vk;
    bool enabled{true};
    HANDLE device{};
    HWND game{};
    Millis next_down{},next_edge{};
    bool down{};
    bool repeating{};
    unsigned repeats{},failures{};
    unsigned short_presses{},long_presses{};
  };
  std::array<Key,2> keys_{{{VK_SPACE},{VK_XBUTTON2}}};
  Millis period_{100};
 public:
  void configure(bool space,bool side,int ms,int hold_ms=150){
    keys_[0].enabled=space;
    keys_[1].enabled=side;
    period_=std::clamp(ms,60,1000);
    hold_threshold_=std::clamp<Millis>(hold_ms,100,400);
  }
  Millis period() const{return period_;}
  Millis hold_threshold() const{return hold_threshold_;}
  unsigned space_count() const{return keys_[0].repeats;}
  unsigned side_count() const{return keys_[1].repeats;}
  unsigned space_short_count() const{return keys_[0].short_presses;}
  unsigned side_short_count() const{return keys_[1].short_presses;}
  unsigned space_long_count() const{return keys_[0].long_presses;}
  unsigned side_long_count() const{return keys_[1].long_presses;}
  unsigned failures() const{return keys_[0].failures+keys_[1].failures;}
  void disconnect(HANDLE device){
    for(auto& k:keys_)if(k.device==device){k.device=nullptr;k.game=nullptr;}
  }
  void input(const RAWINPUT& raw,HWND game,Millis now){
    if(!raw.header.hDevice)return;
    auto edge=[&](Key& k,bool pressed){
      if(!pressed){
        if(k.device==raw.header.hDevice){
          if(!k.repeating)++k.short_presses;
          k.device=nullptr;k.game=nullptr;k.repeating=false;k.down=false;
        }
        return;
      }
      if(!k.enabled||k.device)return; // Includes Windows keyboard auto-repeat.
      k.device=raw.header.hDevice;
      k.game=game;
      k.down=true;
      k.repeating=false;
      k.next_down=0;
      k.next_edge=now+hold_threshold_;
    };
    if(raw.header.dwType==RIM_TYPEKEYBOARD){
      const auto& kb=raw.data.keyboard;
      if(kb.VKey==VK_SPACE && kb.ExtraInformation!=mouse_signature)
        edge(keys_[0],!(kb.Flags&RI_KEY_BREAK));
    }else if(raw.header.dwType==RIM_TYPEMOUSE){
      const auto& mouse=raw.data.mouse;
      if(mouse.ulExtraInformation==mouse_signature)return;
      if(mouse.usButtonFlags&RI_MOUSE_BUTTON_5_DOWN)edge(keys_[1],true);
      if(mouse.usButtonFlags&RI_MOUSE_BUTTON_5_UP)edge(keys_[1],false);
    }
  }
  template<class Sender>
  void tick(Millis now,HWND allowed,int toggle,Sender send){
    for(auto& k:keys_){
      if(!k.game)continue;
      if(k.game!=allowed||k.vk==toggle){k.game=nullptr;continue;}
      if(now<k.next_edge)continue;
      if(!k.repeating){
        // Preserve the physical first press. Only a confirmed hold gets a
        // synthetic release and enters repeat mode.
        if(!send_event(k,true,send))continue;
        k.down=false;
        k.repeating=true;
        ++k.long_presses;
        k.next_down=now+30;
        k.next_edge=k.next_down;
        continue;
      }
      // Give polling games a real release interval. Never burst after a stall.
      if(!send_event(k,false,send))continue;
      k.down=!k.down;
      if(k.down){
        ++k.repeats;
        k.next_down+=period_;
        if(k.next_down<now+50)k.next_down=now+period_;
        k.next_edge=k.next_down-30;
      }else k.next_edge=std::max(k.next_down,now+20);
    }
  }
 private:
  Millis hold_threshold_{150};
  template<class Sender>
  bool send_event(Key& k,bool force_release,Sender& send){
    INPUT event{};
    const bool release=force_release||k.down;
    if(k.vk==VK_SPACE){
      event.type=INPUT_KEYBOARD;
      event.ki.wScan=0x39; // Space
      event.ki.dwFlags=KEYEVENTF_SCANCODE|(release?KEYEVENTF_KEYUP:0);
      event.ki.dwExtraInfo=mouse_signature;
    }else{
      event.type=INPUT_MOUSE;
      event.mi.dwFlags=release?MOUSEEVENTF_XUP:MOUSEEVENTF_XDOWN;
      event.mi.mouseData=XBUTTON2;
      event.mi.dwExtraInfo=mouse_signature;
    }
    if(send(event))return true;
    ++k.failures;k.device=nullptr;k.game=nullptr;k.repeating=false;k.down=false;
    return false;
  }
};
}
