// SPDX-License-Identifier: BSD-3-Clause
// Copyright 2026 Nitrux Latinoamericana S.C. <hello@nxos.org>

#pragma once

#include <algorithm>
#include <cstdint>
#include <istream>
#include <map>
#include <sstream>
#include <string>

namespace GpuUsage
{
struct Client
{
    std::string device;
    std::string id;
    std::map<std::string, std::uint64_t> counters;
};

inline Client readClient(std::istream &input)
{
    Client client;
    std::string line;
    while (std::getline(input, line))
    {
        const auto separator = line.find(':');
        if (separator == std::string::npos)
            continue;
        const auto key = line.substr(0, separator);
        std::istringstream value(line.substr(separator + 1));
        if (key == "drm-pdev")
            value >> client.device;
        else if (key == "drm-client-id")
            value >> client.id;
        else if (key.starts_with("drm-engine-") || key.starts_with("drm-cycles-")
                 || key.starts_with("drm-total-cycles-"))
        {
            std::uint64_t counter;
            if (value >> counter)
                client.counters[key] = counter;
        }
    }
    return client;
}

using Clients = std::map<std::string, Client>;

inline int percentage(Clients &current, const Clients &previous, std::uint64_t elapsedNs)
{
    std::map<std::string, double> engines;
    bool valid = false;
    for (auto &[id, client] : current)
    {
        const auto old = previous.find(id);
        if (old == previous.end())
            continue;
        for (auto &[key, value] : client.counters)
        {
            const bool cycles = key.starts_with("drm-cycles-");
            if (!cycles && (!key.starts_with("drm-engine-") || key.starts_with("drm-engine-capacity-")))
                continue;
            const auto before = old->second.counters.find(key);
            if (before == old->second.counters.end())
                continue;
            // DRM counters may briefly regress; retain the previous high water mark.
            value = std::max(value, before->second);
            const auto engine = key.substr(11);
            if (cycles && client.counters.contains("drm-engine-" + engine))
                continue;
            std::uint64_t interval = elapsedNs;
            if (cycles)
            {
                const auto total = client.counters.find("drm-total-cycles-" + engine);
                const auto oldTotal = old->second.counters.find("drm-total-cycles-" + engine);
                if (total == client.counters.end() || oldTotal == old->second.counters.end()
                    || total->second <= oldTotal->second)
                    continue;
                interval = total->second - oldTotal->second;
            }
            if (interval == 0)
                continue;
            const auto capacity = client.counters.find("drm-engine-capacity-" + engine);
            const auto count = capacity == client.counters.end() ? 1 : std::max<std::uint64_t>(1, capacity->second);
            engines[engine] += 100.0 * double(value - before->second) / double(interval) / double(count);
            valid = true;
        }
    }
    if (!valid)
        return -1;
    double busiest = 0;
    for (const auto &[engine, usage] : engines)
        busiest = std::max(busiest, usage);
    return int(std::clamp(busiest, 0.0, 100.0) + 0.5);
}
} // namespace GpuUsage
