#pragma once
#include "AudioPacketCodec.h"
#include "SpscAudioBlockQueue.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace DbStudioAudio {
// Non-real-time sender-side adapter. The caller owns the queue's sole consumer
// and supplies the absolute first-frame clock and the selected AUX mask.
// The sink must consume/copy the datagram synchronously; it must not retain
// the pointer. A failed sink stops this block and reports the failure.
enum class PumpResult { empty, delivered, invalidBlock, encodeFailed, sinkFailed };
struct PumpReport {
    PumpResult result = PumpResult::empty;
    std::uint64_t queueSequence = 0;
    std::size_t packetsDelivered = 0;
};

template <std::size_t MaxFrames, std::size_t Slots>
class StereoPacketPump {
public:
    using Queue = SpscAudioBlockQueue<32, MaxFrames, Slots>;
    explicit StereoPacketPump(DbStudioNet::AudioPacketStreamEncoder& encoder) noexcept
        : encoder_(encoder) {}

    template <typename Sink>
    PumpReport consume(Queue& queue, std::uint64_t firstFrame,
                       std::uint16_t auxMask, Sink&& sink) {
        PumpReport report{};
        typename Queue::BlockView view{};
        if (!queue.tryAcquire(view)) return report;
        // Release even when the sink throws; the exception remains the caller's.
        struct Lease {
            Queue& queue;
            ~Lease() { queue.release(); }
        } lease{queue};
        report.queueSequence = view.sequence;
        if (view.frames <= 0 || static_cast<std::size_t>(view.frames) > MaxFrames) {
            report.result = PumpResult::invalidBlock;
            return report;
        }
        std::array<std::uint8_t, DbStudioNet::kMaxDatagramBytes> packet{};
        for (std::uint8_t aux = 0; aux < 16; ++aux) {
            if ((auxMask & (std::uint16_t{1} << aux)) == 0) continue;
            for (std::size_t offset = 0; offset < static_cast<std::size_t>(view.frames);
                 offset += DbStudioNet::kMaxFramesPerPacket) {
                std::size_t written = 0;
                const auto result = encoder_.encodeBlockPacket(view.samples, 32, MaxFrames,
                    static_cast<std::size_t>(view.frames), offset, aux, firstFrame,
                    packet.data(), packet.size(), written);
                if (result != DbStudioNet::PacketResult::success) {
                    report.result = PumpResult::encodeFailed;
                    return report;
                }
                if (!sink(aux, packet.data(), written)) {
                    report.result = PumpResult::sinkFailed;
                    return report;
                }
                ++report.packetsDelivered;
            }
        }
        report.result = PumpResult::delivered;
        return report;
    }
private:
    DbStudioNet::AudioPacketStreamEncoder& encoder_;
};
} // namespace DbStudioAudio
