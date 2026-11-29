#include "conversion/LoadCircuit.h"

#include <cmath>
#include <limits>

namespace resonant::conversion {

std::string_view toString(LoadCircuit::Kind kind)
{
    switch (kind) {
    case LoadCircuit::Kind::Open: return "open";
    case LoadCircuit::Kind::Short: return "short";
    case LoadCircuit::Kind::Resistive: return "resistive";
    case LoadCircuit::Kind::Capacitive: return "capacitive";
    case LoadCircuit::Kind::ResistiveCapacitive: return "resistive-capacitive";
    case LoadCircuit::Kind::RectifierStorage: return "rectifier-storage";
    }
    return "open";
}

Result<LoadCircuit::Kind> loadKindFromString(const std::string& text)
{
    for (auto k : {LoadCircuit::Kind::Open, LoadCircuit::Kind::Short, LoadCircuit::Kind::Resistive, LoadCircuit::Kind::Capacitive,
                   LoadCircuit::Kind::ResistiveCapacitive, LoadCircuit::Kind::RectifierStorage})
        if (text == toString(k))
            return k;
    return Result<LoadCircuit::Kind>::failure("the circuit is open, short, resistive, capacitive, resistive-capacitive or rectifier-storage, not '" +
                                              text + "'");
}

Status LoadCircuit::validate() const
{
    const bool needsR = kind == Kind::Resistive || kind == Kind::ResistiveCapacitive || kind == Kind::RectifierStorage;
    const bool needsC = kind == Kind::Capacitive || kind == Kind::ResistiveCapacitive;
    if (needsR && (!(resistance > 0.0) || !std::isfinite(resistance)))
        return Status::failure("a " + std::string(toString(kind)) + " circuit needs a positive resistance");
    if (needsC && (!(capacitance > 0.0) || !std::isfinite(capacitance)))
        return Status::failure("a " + std::string(toString(kind)) + " circuit needs a positive capacitance");
    if (kind == Kind::RectifierStorage) {
        if (!(storageCapacitance > 0.0) || !std::isfinite(storageCapacitance))
            return Status::failure("a rectifier-storage circuit needs a positive storage capacitance");
        if (!(diodeDrop >= 0.0) || !std::isfinite(diodeDrop))
            return Status::failure("the diode drop is zero or more");
    }
    return Status::success();
}

double LoadCircuit::conductance() const
{
    return kind == Kind::Resistive || kind == Kind::ResistiveCapacitive ? 1.0 / resistance : 0.0;
}

double LoadCircuit::loadCapacitance() const
{
    return kind == Kind::Capacitive || kind == Kind::ResistiveCapacitive ? capacitance : 0.0;
}

std::complex<double> LoadCircuit::admittance(double omega) const
{
    return {conductance(), omega * loadCapacitance()};
}

LoadPhasors loadPhasors(const LoadCircuit& c, double omega, std::complex<double> voltage)
{
    LoadPhasors p;
    p.voltage = voltage;
    if (!c.linear() || c.shorted())
        return p;
    p.current = c.admittance(omega) * voltage;
    p.charge = omega > 0.0 ? p.current / std::complex<double>(0.0, omega) : 0.0;
    const double v2 = std::norm(voltage);
    p.averagePower = 0.5 * c.conductance() * v2;
    p.peakPower = c.conductance() * v2;
    p.reactivePower = 0.5 * omega * c.loadCapacitance() * v2;
    p.storedAverage = 0.25 * c.loadCapacitance() * v2;
    p.storedPeak = 0.5 * c.loadCapacitance() * v2;
    return p;
}

std::complex<double> loadVoltage(const LoadCircuit& c, double omega, double sourceCapacitance, std::complex<double> sourceCurrent)
{
    if (c.shorted() || !c.linear())
        return 0.0;
    return sourceCurrent / (std::complex<double>(0.0, omega * sourceCapacitance) + c.admittance(omega));
}

PortRates portRates(const LoadCircuit& c, double cp, const PortState& s, double is)
{
    PortRates r;
    if (c.kind == LoadCircuit::Kind::Short) {
        r.terminalCurrent = is;  // all of the source current flows through the short
        return r;
    }
    if (c.linear()) {
        const double g = c.conductance(), cl = c.loadCapacitance();
        r.dVoltage = (is - g * s.voltage) / (cp + cl);
        r.terminalCurrent = g * s.voltage + cl * r.dVoltage;
        r.loadPower = g * s.voltage * s.voltage;
        return r;
    }
    const double leak = s.storage / c.resistance;
    r.loadPower = s.storage * leak;
    if (s.mode == 0) {
        r.dVoltage = is / cp;
        r.dStorage = -leak / c.storageCapacitance;
        return r;
    }
    // Conducting: the terminal rides on the storage voltage plus two drops.
    const double sign = double(s.mode);
    r.dStorage = (sign * is - leak) / (cp + c.storageCapacitance);
    r.dVoltage = sign * r.dStorage;
    const double bridge = sign * is - cp * r.dStorage;  // into the storage node
    r.terminalCurrent = sign * bridge;
    r.diodePower = 2.0 * c.diodeDrop * bridge;
    return r;
}

bool portSwitch(const LoadCircuit& c, double cp, PortState& s, double is)
{
    if (c.kind != LoadCircuit::Kind::RectifierStorage)
        return false;
    const double threshold = s.storage + 2.0 * c.diodeDrop;
    if (s.mode == 0) {
        if (s.voltage >= threshold && is > 0.0) {
            s.mode = +1;
            s.voltage = threshold;
            return true;
        }
        if (s.voltage <= -threshold && is < 0.0) {
            s.mode = -1;
            s.voltage = -threshold;
            return true;
        }
        return false;
    }
    // Conducting: the terminal follows the storage; leave when the bridge current reverses.
    s.voltage = double(s.mode) * threshold;
    const double dStorage = (double(s.mode) * is - s.storage / c.resistance) / (cp + c.storageCapacitance);
    const double bridge = double(s.mode) * is - cp * dStorage;
    if (bridge <= 0.0) {
        s.mode = 0;
        return true;
    }
    return false;
}

double portStoredEnergy(const LoadCircuit& c, const PortState& s)
{
    if (c.kind == LoadCircuit::Kind::RectifierStorage)
        return 0.5 * c.storageCapacitance * s.storage * s.storage;
    if (c.kind == LoadCircuit::Kind::Short)
        return 0.0;
    return 0.5 * c.loadCapacitance() * s.voltage * s.voltage;
}

Result<LoadTrace> simulateLoad(const LoadCircuit& c, double cp, const std::function<double(double)>& current, double step, double duration)
{
    using R = Result<LoadTrace>;
    if (Status v = c.validate(); !v)
        return R::failure(v.message());
    if (!(cp > 0.0) || !std::isfinite(cp))
        return R::failure("the source needs a positive capacitance");
    if (!(step > 0.0) || !(duration > step))
        return R::failure("the simulation needs a positive step shorter than its duration");
    const size_t n = size_t(std::llround(duration / step));
    if (n > 20000000)
        return R::failure("more than 2e7 steps: lengthen the step or shorten the run");
    LoadTrace out;
    PortState s;
    auto push = [&](double t, const PortRates& r) {
        out.time.push_back(t);
        out.voltage.push_back(s.voltage);
        out.storage.push_back(s.storage);
        out.current.push_back(r.terminalCurrent);
        out.loadPower.push_back(r.loadPower);
    };
    for (size_t i = 0; i < n; ++i) {
        const double t = double(i) * step;
        const int before = s.mode;
        if (portSwitch(c, cp, s, current(t)))
            out.switches += s.mode != before;
        // RK4 on (V, V_s) and on the three energy integrals, the mode held over the step.
        auto rates = [&](double tt, double v, double vs, double& dv, double& dvs, double& pl, double& pd, double& ps) {
            PortState q = s;
            q.voltage = v;
            q.storage = vs;
            const double is = current(tt);
            const PortRates r = portRates(c, cp, q, is);
            dv = r.dVoltage;
            dvs = r.dStorage;
            pl = r.loadPower;
            pd = r.diodePower;
            ps = is * v;
            return r;
        };
        double k[4][5];
        const PortRates r0 = rates(t, s.voltage, s.storage, k[0][0], k[0][1], k[0][2], k[0][3], k[0][4]);
        push(t, r0);
        rates(t + 0.5 * step, s.voltage + 0.5 * step * k[0][0], s.storage + 0.5 * step * k[0][1], k[1][0], k[1][1], k[1][2], k[1][3], k[1][4]);
        rates(t + 0.5 * step, s.voltage + 0.5 * step * k[1][0], s.storage + 0.5 * step * k[1][1], k[2][0], k[2][1], k[2][2], k[2][3], k[2][4]);
        rates(t + step, s.voltage + step * k[2][0], s.storage + step * k[2][1], k[3][0], k[3][1], k[3][2], k[3][3], k[3][4]);
        auto sum = [&](int j) { return step / 6.0 * (k[0][j] + 2.0 * k[1][j] + 2.0 * k[2][j] + k[3][j]); };
        s.voltage += sum(0);
        s.storage += sum(1);
        out.loadEnergy += sum(2);
        out.diodeEnergy += sum(3);
        out.sourceEnergy += sum(4);
    }
    const PortRates last = portRates(c, cp, s, current(double(n) * step));
    push(double(n) * step, last);
    out.storedEnergy = (c.shorted() ? 0.0 : 0.5 * cp * s.voltage * s.voltage) + portStoredEnergy(c, s);
    out.residual = out.sourceEnergy - out.loadEnergy - out.diodeEnergy - out.storedEnergy;
    return out;
}

}  // namespace resonant::conversion
