#include "../Source/StereoPlaybackBuffer.h"
#include <array>
#include <iostream>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << std::endl; return 1; } } while (false)
int main() {
    DbStudioAudio::StereoPlaybackBuffer<4> buffer;
    const float l[] = {1,2,3,4}, r[] = {5,6,7,8};
    std::array<float, 5> a{}, b{};
    CHECK(buffer.push(l,r,3));
    CHECK(!buffer.push(l,r,2));
    CHECK(buffer.size()==3);
    CHECK(buffer.pop(a.data(),b.data(),2)==2);
    CHECK(a[0]==1 && a[1]==2 && b[0]==5 && b[1]==6);
    CHECK(buffer.push(l,r,3));
    CHECK(buffer.pop(a.data(),b.data(),5)==4);
    CHECK(a[0]==3 && a[1]==1 && a[2]==2 && a[3]==3 && a[4]==0);
    CHECK(b[0]==7 && b[1]==5 && b[2]==6 && b[3]==7 && b[4]==0);
    CHECK(buffer.size()==0);
    CHECK(!buffer.push(nullptr,r,1));
    CHECK(buffer.push(l,r,4));
    buffer.reset();
    CHECK(buffer.pop(a.data(),b.data(),1)==0 && a[0]==0 && b[0]==0);
    return 0;
}
