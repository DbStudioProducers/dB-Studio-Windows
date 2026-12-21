#include "../Source/StereoPacketPump.h"
#include <array>
#include <iostream>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << std::endl; return 1; } } while (false)

int main() {
    using namespace DbStudioAudio;
    using namespace DbStudioNet;
    using Pump = StereoPacketPump<160, 2>;
    Pump::Queue queue;
    std::array<std::uint8_t, 16> session{}; session[0] = 1;
    AudioPacketStreamEncoder encoder(session, 48000);
    Pump pump(encoder);
    std::array<std::array<float, 160>, 32> source{};
    std::array<const float*, 32> channels{};
    for (std::size_t c = 0; c < 32; ++c) {
        channels[c] = source[c].data();
        source[c].fill(static_cast<float>(c));
    }
    auto sink = [](std::uint8_t, const std::uint8_t*, std::size_t) { return true; };
    CHECK(pump.consume(queue, 0, 1, sink).result == PumpResult::empty);
    CHECK(queue.tryPush(channels.data(), 130));
    std::size_t calls = 0;
    bool valid = true;
    auto report = pump.consume(queue, 9000, (1u << 0) | (1u << 15),
        [&](std::uint8_t aux, const std::uint8_t* data, std::size_t size) {
            PacketMetadata meta{};
            std::array<float, 128> left{}, right{};
            if (decodeAudioPacket(data, size, meta, left.data(), right.data(), 128) != PacketResult::success)
                valid = false;
            const auto expectedAux = calls < 2 ? 0 : 15;
            const auto part = calls % 2;
            if (aux != expectedAux || meta.streamId != expectedAux ||
                meta.frames != (part == 0 ? 128 : 2) ||
                meta.timestampFrames != (part == 0 ? 9000u : 9128u) ||
                meta.sequence != part || left[0] != expectedAux * 2 ||
                right[0] != expectedAux * 2 + 1) valid = false;
            ++calls;
            return true;
        });
    CHECK(valid && calls == 4 && report.packetsDelivered == 4);
    CHECK(report.result == PumpResult::delivered && report.queueSequence == 0);
    CHECK(queue.tryPush(channels.data(), 4));
    report = pump.consume(queue, 9130, 1, [](auto, auto, auto) { return false; });
    CHECK(report.result == PumpResult::sinkFailed && report.packetsDelivered == 0);
    CHECK(pump.consume(queue, 0, 1, sink).result == PumpResult::empty);
    CHECK(queue.tryPush(channels.data(), 4));
    try {
        pump.consume(queue, 9134, 1, [](auto, auto, auto) -> bool { throw std::runtime_error("sink"); });
        CHECK(false);
    } catch (const std::runtime_error&) {}
    CHECK(pump.consume(queue, 0, 1, sink).result == PumpResult::empty);
    return 0;
}
