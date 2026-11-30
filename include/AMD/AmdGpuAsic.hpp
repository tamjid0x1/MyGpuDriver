#pragma once

#include <cstdint>

namespace GPU::Amd
{
    inline constexpr uint32_t AtiVendorId = 0x1002;
    inline constexpr uint32_t AmdVendorId = 0x1022;

    constexpr bool IsAmdVendor(uint32_t vendorId) noexcept
    {
        return vendorId == AtiVendorId || vendorId == AmdVendorId;
    }

    inline constexpr uint32_t FamilyUnknown = 0x00;
    inline constexpr uint32_t FamilySi = 0x6E;
    inline constexpr uint32_t FamilyTn = 0x69;
    inline constexpr uint32_t FamilyCi = 0x78;
    inline constexpr uint32_t FamilyKv = 0x7D;
    inline constexpr uint32_t FamilyPolaris = 0x82;
    inline constexpr uint32_t FamilyVi = 0x82;
    inline constexpr uint32_t FamilyCz = 0x87;
    inline constexpr uint32_t FamilyAi = 0x8D;
    inline constexpr uint32_t FamilyRv = 0x8E;
    inline constexpr uint32_t FamilyNv = 0x8F;
    inline constexpr uint32_t FamilyVgh = 0x90;
    inline constexpr uint32_t FamilyNv3 = 0x91;
    inline constexpr uint32_t FamilyPhx = 0x94;
    inline constexpr uint32_t FamilyRmb = 0x92;
    inline constexpr uint32_t FamilyRpl = 0x95;
    inline constexpr uint32_t FamilyMdn = 0x97;
    inline constexpr uint32_t FamilyStx = 0x96;
    inline constexpr uint32_t FamilyGfx1170 = 0x9A;
    inline constexpr uint32_t FamilyNv4 = 0x98;

    constexpr bool IsFamily(uint32_t familyId, uint32_t expectedFamily) noexcept
    {
        return familyId == expectedFamily;
    }

    constexpr bool IsFamilyTn(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyTn); }
    constexpr bool IsFamilySi(uint32_t familyId) noexcept { return IsFamily(familyId, FamilySi); }
    constexpr bool IsFamilyCi(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyCi); }
    constexpr bool IsFamilyKv(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyKv); }
    constexpr bool IsFamilyVi(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyVi); }
    constexpr bool IsFamilyCz(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyCz); }
    constexpr bool IsFamilyPolaris(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyPolaris); }
    constexpr bool IsFamilyAi(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyAi); }
    constexpr bool IsFamilyRv(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyRv); }
    constexpr bool IsFamilyNv(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyNv); }
    constexpr bool IsFamilyVgh(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyVgh); }
    constexpr bool IsFamilyNv3(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyNv3); }
    constexpr bool IsFamilyPhx(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyPhx); }
    constexpr bool IsFamilyRmb(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyRmb); }
    constexpr bool IsFamilyRpl(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyRpl); }
    constexpr bool IsFamilyMdn(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyMdn); }
    constexpr bool IsFamilyStx(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyStx); }
    constexpr bool IsFamilyGfx1170(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyGfx1170); }
    constexpr bool IsFamilyNv4(uint32_t familyId) noexcept { return IsFamily(familyId, FamilyNv4); }

    inline constexpr uint32_t AmdGpuUnknown = 0xff;

    struct AsicRevisionRange
    {
        uint32_t Min;
        uint32_t Max;
    };

    namespace AsicRevision
    {
        inline constexpr AsicRevisionRange Tahiti{0x05, 0x14};
        inline constexpr AsicRevisionRange Pitcairn{0x15, 0x28};
        inline constexpr AsicRevisionRange Capeverde{0x29, 0x3C};
        inline constexpr AsicRevisionRange Oland{0x3C, 0x46};
        inline constexpr AsicRevisionRange Hainan{0x46, 0xFF};
        inline constexpr AsicRevisionRange Bonaire{0x14, 0x28};
        inline constexpr AsicRevisionRange Hawaii{0x28, 0x3C};
        inline constexpr AsicRevisionRange Spectre{0x01, 0x41};
        inline constexpr AsicRevisionRange Spooky{0x41, 0x81};
        inline constexpr AsicRevisionRange Kalindi{0x81, 0xA1};
        inline constexpr AsicRevisionRange Godavari{0xA1, 0xFF};
        inline constexpr AsicRevisionRange Iceland{0x01, 0x14};
        inline constexpr AsicRevisionRange Tonga{0x14, 0x28};
        inline constexpr AsicRevisionRange Fiji{0x3C, 0x50};
        inline constexpr AsicRevisionRange Polaris10{0x50, 0x5A};
        inline constexpr AsicRevisionRange Polaris11{0x5A, 0x64};
        inline constexpr AsicRevisionRange Polaris12{0x64, 0x6E};
        inline constexpr AsicRevisionRange Carrizo{0x01, 0x21};
        inline constexpr AsicRevisionRange Bristol{0x10, 0x21};
        inline constexpr AsicRevisionRange Stoney{0x61, 0xFF};
        inline constexpr AsicRevisionRange Vega10{0x01, 0x14};
        inline constexpr AsicRevisionRange Vega12{0x14, 0x28};
        inline constexpr AsicRevisionRange Vega20{0x28, 0x31};
        inline constexpr AsicRevisionRange VegaM{0x6E, 0xFF};
        inline constexpr AsicRevisionRange Raven{0x01, 0x81};
        inline constexpr AsicRevisionRange Raven2{0x81, 0x90};
        inline constexpr AsicRevisionRange Renoir{0x91, 0xFF};
        inline constexpr AsicRevisionRange Navi10{0x01, 0x0A};
        inline constexpr AsicRevisionRange Navi12{0x0A, 0x14};
        inline constexpr AsicRevisionRange Navi14{0x14, 0x28};
        inline constexpr AsicRevisionRange Gfx1013{0x82, 0x86};
        inline constexpr AsicRevisionRange Mi200{0x3C, 0x46};
        inline constexpr AsicRevisionRange Gfx940{0x46, 0xFF};
        inline constexpr AsicRevisionRange Mi100{0x32, 0x3C};
        inline constexpr AsicRevisionRange Navi21{0x28, 0x32};
        inline constexpr AsicRevisionRange Navi22{0x32, 0x3C};
        inline constexpr AsicRevisionRange Navi23{0x3C, 0x46};
        inline constexpr AsicRevisionRange Navi24{0x46, 0x50};
        inline constexpr AsicRevisionRange Navi31{0x01, 0x10};
        inline constexpr AsicRevisionRange Navi32{0x20, 0xFF};
        inline constexpr AsicRevisionRange Navi33{0x10, 0x20};
        inline constexpr AsicRevisionRange Phoenix1{0x01, 0x80};
        inline constexpr AsicRevisionRange Phoenix2{0x80, 0xC0};
        inline constexpr AsicRevisionRange HawkPoint1{0xC0, 0xF0};
        inline constexpr AsicRevisionRange HawkPoint2{0xF0, 0xFF};
        inline constexpr AsicRevisionRange VanGogh{0x01, 0xFF};
        inline constexpr AsicRevisionRange Strix1{0x01, 0x40};
        inline constexpr AsicRevisionRange StrixHalo{0xC0, 0xD0};
        inline constexpr AsicRevisionRange Krackan1{0x40, 0x50};
        inline constexpr AsicRevisionRange Gfx1153{0x50, 0xC0};
        inline constexpr AsicRevisionRange Gfx1156{0xD0, 0xFF};
        inline constexpr AsicRevisionRange Gfx1170{0x01, 0x40};
        inline constexpr AsicRevisionRange Gfx1200{0x40, 0x50};
        inline constexpr AsicRevisionRange Gfx1201{0x50, 0xFF};
        inline constexpr AsicRevisionRange Rembrandt{0x01, 0xFF};
        inline constexpr AsicRevisionRange Raphael{0x01, 0xFF};
        inline constexpr AsicRevisionRange Mendocino{0x01, 0xFF};
    }

    constexpr bool IsAsicRevision(uint32_t revision, AsicRevisionRange range) noexcept
    {
        return revision >= range.Min && revision < range.Max;
    }

    constexpr bool IsTahiti(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Tahiti); }
    constexpr bool IsPitcairn(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Pitcairn); }
    constexpr bool IsCapeverde(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Capeverde); }
    constexpr bool IsOland(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Oland); }
    constexpr bool IsHainan(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Hainan); }
    constexpr bool IsBonaire(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Bonaire); }
    constexpr bool IsHawaii(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Hawaii); }
    constexpr bool IsSpectre(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Spectre); }
    constexpr bool IsSpooky(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Spooky); }
    constexpr bool IsKalindi(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Kalindi); }
    constexpr bool IsGodavari(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Godavari); }
    constexpr bool IsIceland(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Iceland); }
    constexpr bool IsTonga(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Tonga); }
    constexpr bool IsFiji(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Fiji); }
    constexpr bool IsPolaris10(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Polaris10); }
    constexpr bool IsPolaris11(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Polaris11); }
    constexpr bool IsPolaris12(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Polaris12); }
    constexpr bool IsCarrizo(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Carrizo); }
    constexpr bool IsBristol(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Bristol); }
    constexpr bool IsStoney(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Stoney); }
    constexpr bool IsVega10(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Vega10); }
    constexpr bool IsVega12(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Vega12); }
    constexpr bool IsVega20(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Vega20); }
    constexpr bool IsVegaM(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::VegaM); }
    constexpr bool IsRaven(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Raven); }
    constexpr bool IsRaven2(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Raven2); }
    constexpr bool IsRenoir(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Renoir); }
    constexpr bool IsNavi10(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi10); }
    constexpr bool IsNavi12(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi12); }
    constexpr bool IsNavi14(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi14); }
    constexpr bool IsGfx1013(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1013); }
    constexpr bool IsMi200(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Mi200); }
    constexpr bool IsGfx940(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx940); }
    constexpr bool IsMi100(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Mi100); }
    constexpr bool IsNavi21(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi21); }
    constexpr bool IsNavi22(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi22); }
    constexpr bool IsNavi23(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi23); }
    constexpr bool IsNavi24(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi24); }
    constexpr bool IsNavi31(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi31); }
    constexpr bool IsNavi32(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi32); }
    constexpr bool IsNavi33(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Navi33); }
    constexpr bool IsPhoenix1(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Phoenix1); }
    constexpr bool IsPhoenix2(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Phoenix2); }
    constexpr bool IsHawkPoint1(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::HawkPoint1); }
    constexpr bool IsHawkPoint2(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::HawkPoint2); }
    constexpr bool IsVanGogh(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::VanGogh); }
    constexpr bool IsStrix1(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Strix1); }
    constexpr bool IsStrixHalo(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::StrixHalo); }
    constexpr bool IsKrackan1(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Krackan1); }
    constexpr bool IsGfx1153(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1153); }
    constexpr bool IsGfx1156(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1156); }
    constexpr bool IsGfx1170(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1170); }
    constexpr bool IsGfx1200(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1200); }
    constexpr bool IsGfx1201(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Gfx1201); }
    constexpr bool IsRembrandt(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Rembrandt); }
    constexpr bool IsRaphael(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Raphael); }
    constexpr bool IsMendocino(uint32_t revision) noexcept { return IsAsicRevision(revision, AsicRevision::Mendocino); }

    constexpr bool IsKalindiGodavari(uint32_t revision) noexcept { return IsGodavari(revision); }
    constexpr bool IsCarrizoBristol(uint32_t revision) noexcept { return IsBristol(revision); }
}
