#include "coupling/DistributedMessaging.h"

#include "computing/Encoding.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::coupling {

using distributed::Domain;
using distributed::MessageKind;
using distributed::Transport;

namespace {

double siOf(const distributed::Quantity& q)
{
    auto v = q.si();
    return v ? v.value() : q.value;
}

int symbolsOf(int bits, int alphabet)
{
    const double perSymbol = std::log2(static_cast<double>(std::max(alphabet, 2)));
    return std::max(1, static_cast<int>(std::ceil(std::max(bits, 1) / perSymbol)));
}

bool mechanicalQuantity(const std::string& q) { return q == "displacement" || q == "velocity" || q == "acceleration"; }

}  // namespace

Result<MessageNetwork> MessageNetwork::create(const distributed::System& system, const MessagingOptions& options)
{
    using R = Result<MessageNetwork>;
    if (Status v = system.validate(); !v.ok())
        return R::failure(v.message());
    MessageNetwork net;
    net.options_ = options;
    net.random_ = optimization::Random(options.seed);
    for (const auto& ch : system.channels) {
        const Transport tr = ch.transport;
        MessageNetwork::Link t;
        t.channel = &ch;
        t.latency = ch.latency ? siOf(*ch.latency) : 0.0;
        t.bandwidth = ch.bandwidth ? siOf(*ch.bandwidth) : 0.0;
        t.loss = ch.lossProbability;
        t.energyPerBit = ch.energyPerBit ? siOf(*ch.energyPerBit) : 0.0;
        ChannelStatistics st;
        st.channel = ch.identity.id;
        st.transport = std::string(distributed::nameOf(tr));
        if (tr != Transport::Digital) {
            if (!ch.signalling)
                return R::failure("channel " + ch.identity.id + ": a wave-mediated channel needs its signalling (carrier, symbol rate, alphabet, amplitude)");
            const auto& w = *ch.signalling;
            t.wave = true;
            t.alphabet = w.alphabet;
            t.symbolDuration = 1.0 / w.symbolRateHz;
            const Domain domain = tr == Transport::Mechanical ? Domain::Mechanical : Domain::Acoustic;
            const distributed::Node* sender = system.node(ch.from);
            std::string input;
            for (const auto& a : sender->control.actuators) {
                const auto* i = sender->interface(a.interface);
                if (i && i->domain == domain && (a.quantity == "volume-velocity" || a.quantity == "force")) {
                    input = sender->identity.id + "/" + a.id;
                    break;
                }
            }
            if (input.empty())
                return R::failure("channel " + ch.identity.id + ": the sender " + ch.from + " has no " + std::string(distributed::nameOf(domain))
                                  + " actuator to signal with");
            auto solved = solveNetwork(system, w.carrierHz, {{input, Complex(w.sourceAmplitude, 0.0)}}, options.network);
            if (!solved)
                return R::failure("channel " + ch.identity.id + ": " + solved.message());
            const NetworkSolution& s = solved.value();
            for (size_t k = 0; k < s.inputs.size(); ++k)
                if (s.inputs[k].id == input)
                    t.power = s.inputPower[k];
            st.symbolDuration = t.symbolDuration;
            st.transmitPower = t.power;
            for (const auto& dest : ch.to) {
                const distributed::Node* receiver = system.node(dest);
                const distributed::SensorDeclaration* sensor = nullptr;
                for (const auto& sd : receiver->control.sensors) {
                    const auto* i = receiver->interface(sd.interface);
                    if (i && i->domain == domain && (sd.quantity == "pressure" || mechanicalQuantity(sd.quantity))) {
                        sensor = &sd;
                        break;
                    }
                }
                if (!sensor)
                    return R::failure("channel " + ch.identity.id + ": the receiver " + dest + " has no sensor of the channel's domain to detect with");
                double amplitude = 0.0;
                for (size_t o = 0; o < s.outputs.size(); ++o)
                    if (s.outputs[o].id == dest + "/" + sensor->id)
                        amplitude = std::abs(s.y(static_cast<int>(o)));
                t.amplitude[dest] = amplitude;
                double delay = -1.0;
                for (const auto& c : s.couplings)
                    if ((c.from.rfind(ch.from + ".", 0) == 0 && c.to.rfind(dest + ".", 0) == 0)
                        || (c.to.rfind(ch.from + ".", 0) == 0 && c.from.rfind(dest + ".", 0) == 0))
                        delay = std::max(delay, c.delay);
                if (delay < 0.0)
                    delay = (receiver->position - sender->position).norm() / s.medium.soundSpeed;
                t.delay[dest] = delay;
                const double sigma = sensor->characteristics ? sensor->characteristics->noiseRms : 0.0;
                const double fs = sensor->characteristics ? sensor->characteristics->sampleRateHz : 0.0;
                if (sigma > 0.0 && !(fs > 0.0))
                    return R::failure("channel " + ch.identity.id + ": the receiver's sensor " + dest + "/" + sensor->id
                                      + " states noise but no sample rate: its noise density is unknown");
                t.noiseVariance[dest] = sigma * sigma;
                t.sampleRate[dest] = fs;
            }
        }
        net.transports_[ch.identity.id] = t;
        net.order_.push_back(ch.identity.id);
        net.stats_[ch.identity.id] = st;
    }
    // The detection statistics of a nominal 64-bit message, for the record.
    for (auto& [id, t] : net.transports_) {
        if (!t.wave)
            continue;
        for (const auto& [dest, amplitude] : t.amplitude) {
            const double var = t.noiseVariance[dest];
            const double fs = t.sampleRate[dest];
            const double es = var > 0.0 ? amplitude * amplitude * t.symbolDuration * fs / (4.0 * var) : std::numeric_limits<double>::infinity();
            const double ps = std::isfinite(es) ? computing::noncoherentOrthogonalErrorProbability(t.alphabet, es) : 0.0;
            net.stats_[id].esOverN0[dest] = es;
            net.stats_[id].messageErrorProbability[dest] = 1.0 - std::pow(1.0 - ps, symbolsOf(64, t.alphabet));
        }
    }
    return net;
}

void MessageNetwork::degrade(const std::string& channel, bool lost, double extraDelay) { faults_[channel] = {lost, std::max(extraDelay, 0.0)}; }

std::string MessageNetwork::channelFor(const std::string& from, const std::string& to, MessageKind kind) const
{
    for (const auto& id : order_) {
        const auto& ch = *transports_.at(id).channel;
        if (ch.from != from || std::find(ch.to.begin(), ch.to.end(), to) == ch.to.end())
            continue;
        if (std::find(ch.carries.begin(), ch.carries.end(), kind) != ch.carries.end())
            return id;
    }
    return {};
}

double MessageNetwork::latencyOf(const std::string& channel, int bits) const
{
    const auto it = transports_.find(channel);
    if (it == transports_.end())
        return 0.0;
    const Link& t = it->second;
    if (!t.wave)
        return t.latency + (t.bandwidth > 0.0 ? std::max(bits, 1) / t.bandwidth : 0.0);
    double delay = 0.0;
    for (const auto& [dest, d] : t.delay)
        delay = std::max(delay, d);
    return delay + symbolsOf(bits, t.alphabet) * t.symbolDuration;
}

bool MessageNetwork::transmit(const Message& m, double t, const std::map<std::string, double>& interference, bool repeat)
{
    Link& tr = transports_.at(m.channel);
    ChannelStatistics& st = stats_[m.channel];
    const int bits = std::max(m.bits, 1);
    if (repeat)
        ++st.retransmissions;
    else
        ++st.sent;
    const auto fault = faults_.find(m.channel);
    const bool faultLost = fault != faults_.end() && fault->second.first;
    const double faultDelay = fault != faults_.end() ? fault->second.second : 0.0;
    if (!tr.wave) {
        st.energy += bits * tr.energyPerBit;
        if (faultLost || random_.uniform() < tr.loss) {
            ++st.lost;
            return true;
        }
        inFlight_.push_back({m, t + latencyOf(m.channel, bits) + faultDelay, t});
        return true;
    }
    const int symbols = symbolsOf(bits, tr.alphabet);
    st.energy += tr.power * symbols * tr.symbolDuration;
    const double amplitude = tr.amplitude[m.to];
    const double interferenceRms = interference.count(m.to) ? interference.at(m.to) : 0.0;
    const double var = tr.noiseVariance[m.to] + interferenceRms * interferenceRms;
    const double fs = tr.sampleRate[m.to] > 0.0 ? tr.sampleRate[m.to] : 1.0 / tr.symbolDuration;
    const double es = var > 0.0 ? amplitude * amplitude * tr.symbolDuration * fs / (4.0 * var) : std::numeric_limits<double>::infinity();
    const double ps = std::isfinite(es) ? computing::noncoherentOrthogonalErrorProbability(tr.alphabet, es) : 0.0;
    const double success = std::pow(1.0 - ps, symbols) * (1.0 - tr.loss);
    if (faultLost || random_.uniform() >= success) {
        ++st.lost;
        return true;
    }
    inFlight_.push_back({m, t + tr.delay[m.to] + symbols * tr.symbolDuration + faultDelay, t});
    return true;
}

bool MessageNetwork::send(Message m, double t, const std::map<std::string, double>& interferenceRms)
{
    const auto it = transports_.find(m.channel);
    if (it == transports_.end())
        return false;
    const auto& ch = *it->second.channel;
    if (ch.from != m.from || std::find(ch.to.begin(), ch.to.end(), m.to) == ch.to.end())
        return false;
    if (std::find(ch.carries.begin(), ch.carries.end(), m.kind) == ch.carries.end())
        return false;
    if (m.sequence == 0)
        m.sequence = ++nextSequence_[m.from];
    if (m.bits <= 0)
        m.bits = 64;
    transmit(m, t, interferenceRms, false);
    if (m.reliable) {
        const double timeout = options_.retransmitAfter > 0.0 ? options_.retransmitAfter : 3.0 * std::max(latencyOf(m.channel, m.bits), 1e-6);
        pending_.push_back({m, t + timeout, 1, interferenceRms});
    }
    return true;
}

void MessageNetwork::retransmit(double t)
{
    for (auto it = pending_.begin(); it != pending_.end();) {
        if (it->resendAt > t) {
            ++it;
            continue;
        }
        if (it->attempts >= options_.attempts) {
            it = pending_.erase(it);
            continue;
        }
        transmit(it->message, t, it->interference, true);
        ++it->attempts;
        const double timeout = options_.retransmitAfter > 0.0 ? options_.retransmitAfter : 3.0 * std::max(latencyOf(it->message.channel, it->message.bits), 1e-6);
        it->resendAt = t + timeout;
        ++it;
    }
}

std::vector<ReceivedMessage> MessageNetwork::receive(const std::string& node, double t, double localTime)
{
    std::vector<InFlight> arrived;
    for (auto it = inFlight_.begin(); it != inFlight_.end();) {
        if (it->message.to == node && it->arrivesAt <= t) {
            arrived.push_back(*it);
            it = inFlight_.erase(it);
        } else {
            ++it;
        }
    }
    std::sort(arrived.begin(), arrived.end(), [](const InFlight& a, const InFlight& b) { return a.arrivesAt < b.arrivesAt; });
    std::vector<ReceivedMessage> out;
    for (const auto& f : arrived) {
        const Message& m = f.message;
        ChannelStatistics& st = stats_[m.channel];
        if (m.kind == MessageKind::Acknowledgment && m.topic == "ack") {
            const long acked = m.payload.empty() ? -1 : static_cast<long>(m.payload[0]);
            pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
                                          [&](const Pending& p) { return p.message.from == node && p.message.to == m.from && p.message.sequence == acked; }),
                           pending_.end());
            ++st.delivered;
            continue;
        }
        const auto sendAck = [&] {
            if (!m.reliable)
                return;
            const std::string back = channelFor(node, m.from, MessageKind::Acknowledgment);
            if (back.empty())
                return;
            Message ack;
            ack.kind = MessageKind::Acknowledgment;
            ack.from = node;
            ack.to = m.from;
            ack.channel = back;
            ack.stamp = localTime;
            ack.topic = "ack";
            ack.payload = {static_cast<double>(m.sequence)};
            ack.bits = 32;
            send(ack, t);
        };
        if (!seen_[node].insert({m.from, m.sequence}).second) {
            ++st.duplicates;
            sendAck();
            continue;
        }
        const double age = localTime - m.stamp;
        if (m.expiresAfter > 0.0 && age > m.expiresAfter) {
            ++st.expired;
            continue;
        }
        ++st.delivered;
        st.meanLatency += ((f.arrivesAt - f.sentAt) - st.meanLatency) / static_cast<double>(st.delivered);
        sendAck();
        ReceivedMessage r;
        r.message = m;
        r.arrivedAt = f.arrivesAt;
        r.age = age;
        r.stale = options_.maximumAge > 0.0 && age > options_.maximumAge;
        out.push_back(r);
    }
    return out;
}

}  // namespace resonant::coupling
