#include "CampaignRules.h"

#include <span>

namespace {

/**
 * MM7 behavior used whenever the campaign is disabled.
 */
class Mm7CampaignRules final : public CampaignRules {
 public:
    virtual bool enabled() const override {
        return false;
    }

    virtual int partySize() const override {
        return 4;
    }

    virtual std::span<const CampaignFaceRules> extraFaces() const override {
        return {};
    }

    virtual std::optional<Class> classForFace(int) const override {
        return std::nullopt;
    }

    virtual std::optional<int> faceForClass(Class) const override {
        return std::nullopt;
    }

    virtual const CampaignClassRules *classRules(Class) const override {
        return nullptr;
    }

    virtual std::optional<CampaignSpellRules> spellRules(SpellId) const override {
        return std::nullopt;
    }

    virtual std::span<const SpellId> spellbookSpells(MagicSchool) const override {
        return {};
    }
};

} // namespace

const CampaignRules &defaultCampaignRules() {
    static const Mm7CampaignRules mm7Rules;
    return mm7Rules;
}
