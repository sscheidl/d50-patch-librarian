#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace d50 {

// Immutable, structurally valid 448-byte patch. Bytes outside the decoded fields
// are preserved exactly; they are only ever judged by parameter_spec.hpp.
class Patch {
public:
    [[nodiscard]] static Result<Patch> decode(std::span<const std::uint8_t> raw);

    // Audible single-sawtooth template built from documented neutral values.
    [[nodiscard]] static Patch init_saw();

    [[nodiscard]] const PatchBytes& raw() const noexcept { return raw_; }
    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    [[nodiscard]] const std::string& upper_tone_name() const noexcept { return upper_tone_name_; }
    [[nodiscard]] const std::string& lower_tone_name() const noexcept { return lower_tone_name_; }
    [[nodiscard]] int reverb_type() const noexcept { return raw_[reverb_type_offset] + 1; }
    [[nodiscard]] bool uses_bank_reverb() const noexcept { return reverb_type() >= first_bank_reverb; }
    [[nodiscard]] std::uint8_t reverb_balance() const noexcept { return raw_[reverb_balance_offset]; }
    [[nodiscard]] std::uint8_t key_mode() const noexcept { return raw_[key_mode_offset]; }
    [[nodiscard]] std::string sha256() const;

    // Changes exactly the 18 name bytes.
    [[nodiscard]] Result<Patch> renamed(std::string_view new_name) const;

    bool operator==(const Patch& other) const noexcept { return raw_ == other.raw_; }

private:
    Patch() = default;

    PatchBytes raw_{};
    std::string name_;
    std::string upper_tone_name_;
    std::string lower_tone_name_;
};

// One global reverb program 17..32.
class Reverb {
public:
    [[nodiscard]] static Result<Reverb> create(int number, std::span<const std::uint8_t> raw);

    [[nodiscard]] int number() const noexcept { return number_; }
    [[nodiscard]] const ReverbBytes& raw() const noexcept { return raw_; }
    [[nodiscard]] const std::string& sha256() const noexcept { return sha256_; }

    bool operator==(const Reverb& other) const noexcept {
        return number_ == other.number_ && raw_ == other.raw_;
    }

private:
    Reverb() = default;

    int number_{first_bank_reverb};
    ReverbBytes raw_{};
    std::string sha256_;
};

}  // namespace d50
