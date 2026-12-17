#include "vision_aa56.hpp"
#include <cassert>
#include <cstdio>
using namespace chess;
int main() {
    assert(ccitt_false(reinterpret_cast<const uint8_t*>("123456789"),9)==0x29b1);
    std::vector<GroundPiece> pieces;
    for (unsigned n : {0u, 1u, 32u, 33u}) {
        pieces.resize(n);
        for (unsigned i=0; i<n; ++i) {
            auto& p=pieces[i];
            p.box={10,20,30,40,.90f,0};
            p.camp=i%2;
            p.cls=i==0 ? PieceClass::Pawn : i==1 ? PieceClass::AdvisorElephant : PieceClass::Unknown;
            p.cls_conf=.75f;
        }
        auto a=encode_aa56_px(n, 70000+n, 20.7f, true, n==0, pieces);
        assert(a.size()==18+8*std::min(n,32u));
        std::fwrite(a.data(),1,a.size(),stdout);
    }
}
