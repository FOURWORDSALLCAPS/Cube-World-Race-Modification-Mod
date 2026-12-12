#pragma once
#include "feature.h"
#include <string>

// On/off switches loaded once at startup. A missing file or key leaves the mechanic on.
class FeatureConfig {
public:
    static FeatureConfig& Instance();

    void Load();
    bool Enabled(Feature feature) const;

private:
    FeatureConfig();
    void ApplyLine(const std::string& line);

    bool enabled_[static_cast<int>(Feature::Count)];
};
