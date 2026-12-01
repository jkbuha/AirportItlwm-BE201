// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
#pragma once
class BE201RxService {
 unsigned consecutive=0;
public:
 bool shouldYield(bool booted,bool queued){
  if(!booted || !queued || consecutive>=4){consecutive=0;return true;}
  ++consecutive;return false;
 }
};
