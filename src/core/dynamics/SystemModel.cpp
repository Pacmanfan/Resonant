#include "dynamics/SystemModel.h"

#include "foundation/Dimensions.h"

#include <set>

namespace resonant::dynamics {

std::string_view toString(Role role)
{
    switch (role) {
    case Role::State: return "state";
    case Role::Parameter: return "parameter";
    case Role::Excitation: return "excitation";
    case Role::Control: return "control";
    case Role::Measured: return "measured";
    case Role::Derived: return "derived";
    }
    return "state";
}

int StateModel::find(const std::vector<Variable>& list, std::string_view name) const
{
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].name == name)
            return static_cast<int>(i);
    return -1;
}

Status StateModel::validate() const
{
    if (states.empty())
        return Status::failure("a state model needs at least one state");
    if (!derivative)
        return Status::failure("the state model '" + id + "' has no derivative");
    if (!outputs.empty() && !output)
        return Status::failure("the state model '" + id + "' lists outputs but has no output function");
    std::set<std::string> names;
    const auto check = [&](const std::vector<Variable>& list, const char* what, std::initializer_list<Role> roles) -> Status {
        for (const Variable& v : list) {
            if (v.name.empty())
                return Status::failure(std::string("a ") + what + " of the state model '" + id + "' has no name");
            if (!names.insert(v.name).second)
                return Status::failure("the name '" + v.name + "' is used twice in the state model '" + id + "'");
            bool roleOk = false;
            for (Role r : roles)
                roleOk = roleOk || v.role == r;
            if (!roleOk)
                return Status::failure("'" + v.name + "' is listed as a " + what + " but has the role " + std::string(toString(v.role)));
            if (!parseUnit(v.unit))
                return Status::failure("the unit '" + v.unit + "' of '" + v.name + "' is not an SI unit expression");
        }
        return Status::success();
    };
    if (Status s = check(states, "state", {Role::State}); !s)
        return s;
    if (Status s = check(inputs, "input", {Role::Excitation, Role::Control}); !s)
        return s;
    if (Status s = check(parameters, "parameter", {Role::Parameter}); !s)
        return s;
    return check(outputs, "output", {Role::Measured, Role::Derived});
}

}  // namespace resonant::dynamics
