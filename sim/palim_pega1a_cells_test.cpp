// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
#include "Vpalim_pega1a_cells.h"
#include "verilated.h"
#include <iostream>
int main(){VerilatedContext c;Vpalim_pega1a_cells d{&c};unsigned checks=0;
 for(unsigned w:{8u,9u,16u,18u})for(unsigned n=0;n<8192;n++){
  d.width=w;d.position=n;d.eval();checks+=2;
  if(d.column!=n/w || d.dot!=n%w){std::cerr<<"cell quotient/remainder width="<<w<<" position="<<n<<'\n';return 1;}
 }
 std::cout<<"{\"schema\":\"pega1a-cell-arithmetic-v1\",\"passed\":true,\"checks\":"<<checks<<"}\n";
 return 0;
}
