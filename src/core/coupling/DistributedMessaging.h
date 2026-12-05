#pragma once

// Messages between the controllers of a distributed system, and the channels that carry them
// (Prompt 38 stage 3, REQ-CHAT-20261128-175; RES-DPS-015, ADR-000286).
//
// The protocol is independent of the channel: a message has a kind, a sender, a sequence number,
// the sender's local time stamp, an expiry and a payload. The receiver drops duplicates (a
// sender and sequence it has seen), drops expired messages (judged by its own clock) and flags
// stale ones (older than the age its law accepts). A reliable message is acknowledged; the
// sender repeats it after a time-out, so a lost acknowledgment produces a duplicate.
//
// Channels (the stated relation of the system, RES-DPS-004):
//   digital    latency = stated latency + bits / bandwidth; lost with the stated probability;
//              energy = bits x energy per bit. It is data, not a wave.
//   acoustic / mechanical (wave-mediated): the message is M-ary frequency-shift keying on the
//              physical wave field. The received tone amplitude A at each destination is the
//              network operator's pressure there with the sender's actuator at the signalling
//              amplitude (coupling/DistributedNetwork.h, all scattering included). With the
//              receiver's sensor noise sigma per sample at its sample rate fs, and interference
//              of peak amplitude a_i (variance a_i^2 / 2) in the band treated as Gaussian noise,
//                  Es / N0 = (A^2 / 2) T_s / N0,   N0 = 2 (sigma^2 + a_i^2 / 2) / fs,
//              the symbol error probability is the noncoherent orthogonal M-ary one
//              (computing::noncoherentOrthogonalErrorProbability, Proakis 4.5-43), a message of
//              n symbols arrives with probability (1 - P_s)^n, after the propagation delay plus
//              n symbol durations. Its energy is the power the sender's actuator injects
//              (from the network operator) over that duration.
// The physical channel is evaluated once per frequency; a change of the network (a node's
// state) after that is not seen by an already built channel.

#include "coupling/DistributedNetwork.h"
#include "distributed/DistributedSystem.h"
#include "optimization/Random.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace resonant::coupling {

struct Message {
    distributed::MessageKind kind = distributed::MessageKind::Measurement;
    std::string from, to, channel;  // `to` one destination
    long sequence = 0;              // per sender
    double stamp = 0.0;             // s, the sender's local time when sent
    double expiresAfter = 0.0;      // s after the stamp (0: never)
    bool reliable = false;          // acknowledged; repeated until acknowledged (at most `attempts`)
    std::string topic;              // what the payload is (e.g. "pressure-square", "phase", "pilot-now")
    std::vector<double> payload;
    int bits = 0;                   // its size on the channel
};

struct ReceivedMessage {
    Message message;
    double arrivedAt = 0.0;  // s, true time
    double age = 0.0;        // s, the receiver's local time at arrival minus the stamp
    bool stale = false;
};

// What a channel did, from the simulation's side.
struct ChannelStatistics {
    std::string channel, transport;
    long sent = 0, delivered = 0, lost = 0, duplicates = 0, expired = 0, retransmissions = 0;
    double energy = 0.0;               // J
    double meanLatency = 0.0;          // s, of delivered messages
    std::map<std::string, double> messageErrorProbability;  // wave channels: per destination, for a 64-bit message
    std::map<std::string, double> esOverN0;                 // wave channels: per destination
    double symbolDuration = 0.0;       // wave channels, s
    double transmitPower = 0.0;        // wave channels, W injected while signalling
};

struct MessagingOptions {
    double frequencyHz = 0.0;     // the operating tone, for in-band interference
    std::uint64_t seed = 1;
    double maximumAge = 0.0;      // s: older is flagged stale (0: never)
    double retransmitAfter = 0.0; // s: a reliable message is repeated this long after sending (0: 3 x the channel's latency)
    int attempts = 3;
    NetworkOptions network;       // materials and shunts of the network (stage 4), for wave channels
};

class MessageNetwork {
public:
    // Builds the transports of every channel of the system (wave channels from the network operator).
    static Result<MessageNetwork> create(const distributed::System& system, const MessagingOptions& options);

    // Sends a message from `message.from` on `message.channel` to `message.to` at true time t. The
    // sender's local time stamp is set by the caller. interferenceRms: the in-band field at each
    // destination (Pa rms), for wave channels. Returns false when the channel does not join them.
    bool send(Message message, double t, const std::map<std::string, double>& interferenceRms = {});
    // The messages for `node` that arrived by true time t, after the protocol's checks; localTime
    // is the receiver's clock now (for expiry and age). Acknowledgments are consumed here.
    std::vector<ReceivedMessage> receive(const std::string& node, double t, double localTime);
    // Repeats unacknowledged reliable messages whose time-out passed.
    void retransmit(double t);
    // A fault of a channel (stage 5): every message lost, or delayed by extraDelay s, until cleared.
    void degrade(const std::string& channel, bool lost, double extraDelay);
    void clearFault(const std::string& channel) { faults_.erase(channel); }

    // The channel that joins `from` to `to` and carries `kind` (the first in the system's order), or empty.
    std::string channelFor(const std::string& from, const std::string& to, distributed::MessageKind kind) const;
    const std::map<std::string, ChannelStatistics>& statistics() const { return stats_; }
    double latencyOf(const std::string& channel, int bits) const;  // the nominal latency of a message

private:
    struct Link {
        const distributed::InformationChannel* channel = nullptr;
        double latency = 0.0, bandwidth = 0.0, loss = 0.0, energyPerBit = 0.0;
        bool wave = false;
        double symbolDuration = 0.0, power = 0.0;
        int alphabet = 2;
        std::map<std::string, double> amplitude, delay, noiseVariance, sampleRate;  // per destination
    };
    struct InFlight {
        Message message;
        double arrivesAt = 0.0, sentAt = 0.0;  // true time
    };
    struct Pending {
        Message message;
        double resendAt = 0.0;
        int attempts = 0;
        std::map<std::string, double> interference;
    };
    MessageNetwork() = default;
    bool transmit(const Message& m, double t, const std::map<std::string, double>& interference, bool repeat);

    MessagingOptions options_;
    std::map<std::string, Link> transports_;
    std::map<std::string, std::pair<bool, double>> faults_;  // channel -> (lost, extra delay)
    std::vector<std::string> order_;
    std::vector<InFlight> inFlight_;
    std::vector<Pending> pending_;
    std::map<std::string, std::set<std::pair<std::string, long>>> seen_;  // receiver -> (sender, sequence)
    std::map<std::string, ChannelStatistics> stats_;
    std::map<std::string, long> nextSequence_;
    optimization::Random random_{1};
};

}  // namespace resonant::coupling
