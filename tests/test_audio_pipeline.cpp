#include "../Source/StereoPacketPump.h"
#include "../Source/StereoPlaybackBuffer.h"
#include <array>
#include <iostream>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << std::endl; return 1; } } while (false)
int main() {
    using namespace DbStudioAudio;
    using namespace DbStudioNet;
    using Pump = StereoPacketPump<160, 2>;
    Pump::Queue queue;
    std::array<std::array<float, 160>, 32> source{};
    std::array<const float*, 32> channels{};
    for (std::size_t ch=0; ch<32; ++ch) {
        channels[ch] = source[ch].data();
        for (std::size_t i=0; i<160; ++i)
            source[ch][i] = static_cast<float>(ch * 160 + i);
    }
    std::array<std::uint8_t,16> session{}; session[0]=1;
    AudioPacketStreamEncoder encoder(session, 48000);
    Pump pump(encoder);
    StereoPlaybackBuffer<160> playback;
    CHECK(queue.tryPush(channels.data(),160));
    bool valid=true;
    std::uint64_t expectedTimestamp=1000;
    auto report=pump.consume(queue,1000,1u<<3,[&](std::uint8_t aux,const std::uint8_t* data,std::size_t size) {
        PacketMetadata meta{};
        std::array<float,128> left{},right{};
        if (aux!=3 || decodeAudioPacket(data,size,meta,left.data(),right.data(),128)!=PacketResult::success) {
            valid=false; return false;
        }
        if (meta.streamId!=3 || meta.timestampFrames!=expectedTimestamp ||
            !playback.push(left.data(),right.data(),meta.frames)) {
            valid=false; return false;
        }
        expectedTimestamp+=meta.frames;
        return true;
    });
    CHECK(valid && report.result==PumpResult::delivered && report.packetsDelivered==2);
    CHECK(playback.size()==160 && expectedTimestamp==1160);
    std::array<float,164> left{},right{};
    CHECK(playback.pop(left.data(),right.data(),164)==160);
    for (std::size_t i=0;i<160;++i) {
        CHECK(left[i]==source[6][i]);
        CHECK(right[i]==source[7][i]);
    }
    for (std::size_t i=160;i<164;++i) CHECK(left[i]==0 && right[i]==0);
    return 0;
}
