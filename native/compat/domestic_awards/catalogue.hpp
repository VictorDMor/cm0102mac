#pragma once
#include "registration.hpp"

namespace cm::aot::domestic_awards {
// Each source's frame records the bindings used while assembling its
// award array. A database cell identifies the award independently of
// the season's ID assignment. The last two weights belong to the local
// and world reputation calculations.
inline constexpr RegistrationFrame argentinaFrame{
    0x10435940, 0x90, 30, 31, 27, 26, 0, 28, 29, 0x1043597c, 91, 0x15, 0x50,
    {{{28, -0x7ba8}, {29, -0x4a8c}}}};
inline constexpr AwardSpec argentinaAwards[]{
    {0x104359ec, 0x10435a34, Prize::team, -0x6dc4, -0x7b6c, 2000, 0, 1, 0, 1},
    {0x10435a44, 0x10435a88, Prize::team, -0x6dc8, -0x6838, 1000, 0, 1, 0, 1},
};

inline constexpr RegistrationFrame belgiumFrame{
    0x1043a0a0, 0xa0, 27, 28, 30, 29, 0, 23, 24, 0x1043a0e8, 105, 0x13, 0x50,
    {{{31, -0x6968}, {25, -0x6784}, {26, -0x6780}, {23, -0x7ba8}, {24, -0x4a60}}}};
inline constexpr AwardSpec belgiumAwards[]{
    {0x1043a158, 0x1043a19c, Prize::annual, -0x6d50, 0, 6000, 1500, 1, 0, 0},
    {0x1043a1ac, 0x1043a1f4, Prize::annual, -0x6c24, 0, 5000, 2500, 0, 0, 1},
    {0x1043a204, 0x1043a248, Prize::team, -0x6e78, -0x6780, 0, 0, 1, 0, 1},
    {0x1043a258, 0x1043a2a0, Prize::annual, -0x6ed4, -0x6780, 3000, 1500, 1, 1, 1},
    {0x1043a2b0, 0x1043a2f8, Prize::annual, -0x6c2c, -0x6780, 5000, 1500, 1, 0, 1},
    {0x1043a308, 0x1043a350, Prize::annual, -0x6ed8, -0x6780, 4000, 1500, 1, 0, 1},
    {0x1043a360, 0x1043a3a4, Prize::team, -0x6e7c, -0x6784, 0, 0, 1, 0, 1},
    {0x1043a3b4, 0x1043a3fc, Prize::annual, -0x6edc, -0x6784, 1500, 750, 1, 1, 1},
    {0x1043a40c, 0x1043a454, Prize::annual, -0x70bc, -0x6784, 1000, 700, 1, 0, 1},
    {0x1043a464, 0x1043a4a8, Prize::team, -0x6ee0, -0x6968, 0, 0, 1, 0, 1},
    {0x1043a4b8, 0x1043a4fc, Prize::annual, -0x6ee8, -0x6968, 750, 350, 1, 1, 1},
};

inline constexpr RegistrationFrame brazilFrame{
    0x1043a900, 0xc0, 16, 17, 19, 18, 0, 13, 15, 0x1043a970, 163, 0x12, 0x50,
    {{{20, -0x6b4c}, {21, -0x6b78}, {22, -0x6b58}, {23, -0x6b6c}, {24, -0x6b40}, {25, -0x6b30},
      {26, -0x6b70}, {27, -0x6b50}, {28, -0x6b64}, {29, -0x6b34}, {14, -0x6b5c}, {30, -0x6b7c},
      {31, -0x6b88}, {13, -0x7ba8}, {15, -0x4a5c}}}};
inline constexpr AwardSpec brazilAwards[]{
    {0x1043a9e0, 0x1043aa24, Prize::team, -0x710c, -0x6b88, 2000, 0, 1, 0, 1},
    {0x1043aa34, 0x1043aa7c, Prize::annual, -0x7108, -0x6b88, 6000, 3500, 0, 0, 1},
    {0x1043aa8c, 0x1043aad4, Prize::annual, -0x7114, -0x6b88, 7000, 3000, 0, 1, 1},
    {0x1043aae4, 0x1043ab2c, Prize::annual, -0x7118, -0x6b88, 5000, 2500, 0, 0, 1},
    {0x1043ab3c, 0x1043ab80, Prize::team, -0x7110, -0x6b88, 5000, 2000, 0, 0, 1},
    {0x1043ab90, 0x1043abd4, Prize::team, -0x7120, -0x6b7c, 1000, 0, 1, 0, 1},
    {0x1043abe4, 0x1043ac2c, Prize::annual, -0x711c, -0x6b7c, 3000, 500, 0, 0, 1},
    {0x1043ac3c, 0x1043ac84, Prize::annual, -0x7128, -0x6b7c, 3500, 500, 0, 1, 1},
    {0x1043ac94, 0x1043acdc, Prize::annual, -0x712c, -0x6b7c, 2500, 1000, 0, 0, 1},
    {0x1043acec, 0x1043ad30, Prize::team, -0x7124, -0x6b7c, 2500, 100, 0, 0, 1},
    {0x1043ad40, 0x1043ad84, Prize::team, -0x714c, -0x6b5c, 500, 0, 1, 0, 1},
    {0x1043ad94, 0x1043addc, Prize::annual, -0x7148, -0x6b5c, 5000, 1500, 0, 0, 1},
    {0x1043adec, 0x1043ae34, Prize::annual, -0x7150, -0x6b5c, 4500, 1000, 0, 1, 1},
    {0x1043ae44, 0x1043ae8c, Prize::annual, -0x7144, -0x6b5c, 3000, 0, 0, 0, 1},
    {0x1043ae9c, 0x1043aee0, Prize::team, -0x715c, -0x6b34, 500, 0, 1, 0, 1},
    {0x1043aef0, 0x1043af38, Prize::annual, -0x7158, -0x6b34, 5000, 1500, 0, 0, 1},
    {0x1043af48, 0x1043af90, Prize::annual, -0x7160, -0x6b34, 4500, 1000, 0, 1, 1},
    {0x1043afa0, 0x1043afe8, Prize::annual, -0x7154, -0x6b34, 3000, 0, 0, 0, 1},
    {0x1043aff8, 0x1043b03c, Prize::team, -0x716c, -0x6b64, 500, 0, 1, 0, 1},
    {0x1043b04c, 0x1043b094, Prize::annual, -0x7168, -0x6b64, 5000, 1500, 0, 0, 1},
    {0x1043b0a4, 0x1043b0ec, Prize::annual, -0x7170, -0x6b64, 4500, 1000, 0, 1, 1},
    {0x1043b0fc, 0x1043b144, Prize::annual, -0x7164, -0x6b64, 3000, 0, 0, 0, 1},
    {0x1043b154, 0x1043b198, Prize::team, -0x717c, -0x6b50, 500, 0, 1, 0, 1},
    {0x1043b1a8, 0x1043b1f0, Prize::annual, -0x7178, -0x6b50, 5000, 1500, 0, 0, 1},
    {0x1043b200, 0x1043b248, Prize::annual, -0x7180, -0x6b50, 4500, 1000, 0, 1, 1},
    {0x1043b258, 0x1043b2a0, Prize::annual, -0x7174, -0x6b50, 3000, 0, 0, 0, 1},
    {0x1043b2b0, 0x1043b2f4, Prize::team, -0x718c, -0x6b70, 500, 0, 1, 0, 1},
    {0x1043b304, 0x1043b34c, Prize::annual, -0x7188, -0x6b70, 5000, 1500, 0, 0, 1},
    {0x1043b35c, 0x1043b3a4, Prize::annual, -0x7190, -0x6b70, 4500, 1000, 0, 1, 1},
    {0x1043b3b4, 0x1043b3fc, Prize::annual, -0x7184, -0x6b70, 3000, 0, 0, 0, 1},
    {0x1043b40c, 0x1043b450, Prize::team, -0x719c, -0x6b30, 500, 0, 1, 0, 1},
    {0x1043b460, 0x1043b4a8, Prize::annual, -0x7198, -0x6b30, 5000, 1500, 0, 0, 1},
    {0x1043b4b8, 0x1043b500, Prize::annual, -0x71a0, -0x6b30, 4500, 1000, 0, 1, 1},
    {0x1043b510, 0x1043b558, Prize::annual, -0x7194, -0x6b30, 3000, 0, 0, 0, 1},
    {0x1043b568, 0x1043b5ac, Prize::team, -0x71ac, -0x6b40, 500, 0, 1, 0, 1},
    {0x1043b5bc, 0x1043b604, Prize::annual, -0x71a8, -0x6b40, 5000, 1500, 0, 0, 1},
    {0x1043b614, 0x1043b65c, Prize::annual, -0x71b0, -0x6b40, 4500, 1000, 0, 1, 1},
    {0x1043b66c, 0x1043b6b4, Prize::annual, -0x71a4, -0x6b40, 3000, 0, 0, 0, 1},
    {0x1043b6c4, 0x1043b708, Prize::team, -0x71bc, -0x6b6c, 500, 0, 1, 0, 1},
    {0x1043b718, 0x1043b760, Prize::annual, -0x71b8, -0x6b6c, 5000, 1500, 0, 0, 1},
    {0x1043b770, 0x1043b7b8, Prize::annual, -0x71c0, -0x6b6c, 4500, 1000, 0, 1, 1},
    {0x1043b7c8, 0x1043b810, Prize::annual, -0x71b4, -0x6b6c, 3000, 0, 0, 0, 1},
    {0x1043b820, 0x1043b864, Prize::team, -0x71cc, -0x6b58, 500, 0, 1, 0, 1},
    {0x1043b874, 0x1043b8bc, Prize::annual, -0x71c8, -0x6b58, 5000, 1500, 0, 0, 1},
    {0x1043b8cc, 0x1043b914, Prize::annual, -0x71d0, -0x6b58, 4500, 1000, 0, 1, 1},
    {0x1043b924, 0x1043b96c, Prize::annual, -0x71c4, -0x6b58, 3000, 0, 0, 0, 1},
    {0x1043b97c, 0x1043b9c0, Prize::team, -0x71dc, -0x6b78, 500, 0, 1, 0, 1},
    {0x1043b9d0, 0x1043ba18, Prize::annual, -0x71d8, -0x6b78, 5000, 1500, 0, 0, 1},
    {0x1043ba28, 0x1043ba70, Prize::annual, -0x71e0, -0x6b78, 4500, 1000, 0, 1, 1},
    {0x1043ba80, 0x1043bac8, Prize::annual, -0x71d4, -0x6b78, 3000, 0, 0, 0, 1},
    {0x1043bad8, 0x1043bb1c, Prize::team, -0x71ec, -0x6b4c, 500, 0, 1, 0, 1},
    {0x1043bb2c, 0x1043bb74, Prize::annual, -0x71e8, -0x6b4c, 5000, 1500, 0, 0, 1},
    {0x1043bb84, 0x1043bbcc, Prize::annual, -0x71f0, -0x6b4c, 4500, 1000, 0, 1, 1},
    {0x1043bbdc, 0x1043bc24, Prize::annual, -0x71e4, -0x6b4c, 3000, 0, 0, 0, 1},
    {0x1043bc34, 0x1043bc7c, Prize::team, -0x71fc, -0x6b80, 500, 0, 1, 0, 1},
    {0x1043bc8c, 0x1043bcd8, Prize::annual, -0x71f8, -0x6b80, 5000, 1500, 0, 0, 1},
    {0x1043bce8, 0x1043bd34, Prize::annual, -0x7200, -0x6b80, 4500, 1000, 0, 1, 1},
    {0x1043bd44, 0x1043bd8c, Prize::annual, -0x71f4, -0x6b80, 3000, 0, 0, 0, 1},
};

inline constexpr RegistrationFrame denmarkFrame{
    0x1043ca40, 0xa0, 25, 26, 28, 27, 0, 23, 24, 0x1043ca88, 103, 0x13, 0x50,
    {{{29, -0x6798}, {30, -0x6794}, {31, -0x6790}, {23, -0x7ba8}, {24, -0x4a58}}}};
inline constexpr AwardSpec denmarkAwards[]{
    {0x1043caf8, 0x1043cb40, Prize::annual, -0x6c34, 0, 6000, 2500, 0, 0, 1},
    {0x1043cb50, 0x1043cb94, Prize::team, -0x6e6c, -0x6790, 0, 0, 1, 0, 1},
    {0x1043cba4, 0x1043cbec, Prize::annual, -0x6c38, -0x6790, 5000, 1500, 1, 0, 1},
    {0x1043cbfc, 0x1043cc44, Prize::annual, -0x6c3c, -0x6790, 4500, 1000, 1, 0, 1},
    {0x1043cc54, 0x1043cc98, Prize::team, -0x6e70, -0x6794, 0, 0, 1, 0, 1},
    {0x1043cca8, 0x1043ccf0, Prize::annual, -0x6c40, -0x6794, 3000, 0, 1, 0, 1},
    {0x1043cd00, 0x1043cd48, Prize::annual, -0x6c44, -0x6794, 2000, 0, 1, 0, 1},
    {0x1043cd58, 0x1043cd9c, Prize::team, -0x6e74, -0x6798, 0, 0, 1, 0, 1},
    {0x1043cdac, 0x1043cdf4, Prize::annual, -0x6c4c, -0x6798, 2000, 0, 1, 0, 1},
    {0x1043ce04, 0x1043ce48, Prize::annual, -0x6c54, -0x6798, 1000, 0, 1, 0, 1},
};

inline constexpr RegistrationFrame englandFrame{
    0x1043d2c0, 0xb0, 30, 29, 28, 31, 27, 19, 20, 0x1043d33c, 149, 0x13, 0x58,
    {{{5, -0x7b80}, {21, -0x6874}, {22, -0x67ac}, {24, -0x67a8}, {25, -0x67a4}, {23, -0x67a0},
      {19, -0x7ba8}, {20, -0x4a54}}}, 26};
inline constexpr AwardSpec englandAwards[]{
    {0x1043d3ac, 0x1043d3f4, Prize::annual, -0x6bb4, 0, 8000, 5000, 1, 0, 1},
    {0x1043d404, 0x1043d44c, Prize::annual, -0x6bb8, 0, 7000, 3500, 1, 0, 1},
    {0x1043d45c, 0x1043d4a0, Prize::team, -0x6bec, -0x67a0, 4000, 500, 1, 0, 1},
    {0x1043d4b0, 0x1043d4fc, Prize::monthly, -0x6d58, -0x67a0, 5000, 1500, 7, 4, 0},
    {0x1043d50c, 0x1043d558, Prize::monthly, -0x6bcc, -0x67a0, 5000, 1500, 7, 4, 1},
    {0x1043d568, 0x1043d5b4, Prize::monthly, -0x6bdc, -0x67a0, 4500, 1000, 7, 4, 1},
    {0x1043d5c4, 0x1043d608, Prize::annual, -0x6d54, -0x67a0, 7500, 3500, 1, 0, 0},
    {0x1043d618, 0x1043d65c, Prize::team, -0x6bbc, -0x67a0, 6500, 2500, 1, 0, 1},
    {0x1043d66c, 0x1043d6b0, Prize::team, -0x6bf0, -0x67a4, 3000, 500, 1, 0, 1},
    {0x1043d6c0, 0x1043d70c, Prize::monthly, -0x6d60, -0x67a4, 3000, 500, 7, 4, 0},
    {0x1043d71c, 0x1043d768, Prize::monthly, -0x6bd0, -0x67a4, 3500, 500, 7, 4, 1},
    {0x1043d778, 0x1043d7c4, Prize::monthly, -0x6be0, -0x67a4, 3000, 500, 7, 4, 1},
    {0x1043d7d4, 0x1043d818, Prize::annual, -0x6d5c, -0x67a4, 5000, 500, 1, 0, 0},
    {0x1043d828, 0x1043d86c, Prize::team, -0x6bc0, -0x67a4, 4500, 500, 1, 0, 1},
    {0x1043d87c, 0x1043d8c0, Prize::team, -0x6bf4, -0x67a8, 2000, 0, 1, 0, 1},
    {0x1043d8d0, 0x1043d91c, Prize::monthly, -0x6d68, -0x67a8, 2000, 0, 7, 4, 0},
    {0x1043d92c, 0x1043d978, Prize::monthly, -0x6bd4, -0x67a8, 2500, 0, 7, 4, 1},
    {0x1043d988, 0x1043d9d4, Prize::monthly, -0x6be4, -0x67a8, 2000, 0, 7, 4, 1},
    {0x1043d9e4, 0x1043da28, Prize::annual, -0x6d64, -0x67a8, 3000, 0, 1, 0, 0},
    {0x1043da38, 0x1043da7c, Prize::team, -0x6bc4, -0x67a8, 3000, 0, 1, 0, 1},
    {0x1043da8c, 0x1043dad0, Prize::team, -0x6bf8, -0x67ac, 1500, 0, 1, 0, 1},
    {0x1043dae0, 0x1043db2c, Prize::monthly, -0x6d70, -0x67ac, 1000, 0, 7, 4, 0},
    {0x1043db3c, 0x1043db88, Prize::monthly, -0x6bd8, -0x67ac, 1750, 0, 7, 4, 1},
    {0x1043db98, 0x1043dbe4, Prize::monthly, -0x6be8, -0x67ac, 1500, 0, 7, 4, 1},
    {0x1043dbf4, 0x1043dc38, Prize::annual, -0x6d6c, -0x67ac, 2000, 0, 1, 0, 0},
    {0x1043dc48, 0x1043dc8c, Prize::team, -0x6bc8, -0x67ac, 2000, 0, 1, 0, 1},
    {0x1043dcac, 0x1043dcf0, Prize::team, -0x6e14, -0x6874, 1500, 0, 1, 0, 1},
    {0x1043dd00, 0x1043dd4c, Prize::monthly, -0x6e04, -0x6874, 1000, 0, 7, 4, 0},
    {0x1043dd5c, 0x1043dda8, Prize::monthly, -0x6e10, -0x6874, 1750, 0, 7, 4, 1},
    {0x1043ddb8, 0x1043de04, Prize::monthly, -0x6e18, -0x6874, 1500, 0, 7, 4, 1},
    {0x1043de14, 0x1043de58, Prize::annual, -0x6e0c, -0x6874, 2000, 0, 1, 0, 0},
    {0x1043de68, 0x1043dea8, Prize::team, -0x6e08, -0x6874, 2000, 0, 1, 0, 1},
};

inline constexpr RegistrationFrame franceFrame{
    0x1043e690, 0xa0, 30, 29, 28, 31, 0, 23, 24, 0x1043e6d8, 116, 0x12, 0x50,
    {{{25, -0x67b8}, {27, -0x67b4}, {26, -0x67b0}, {23, -0x7ba8}, {24, -0x4a50}}}};
inline constexpr AwardSpec franceAwards[]{
    {0x1043e748, 0x1043e78c, Prize::annual, -0x6d74, 0, 6000, 2500, 1, 0, 0},
    {0x1043e79c, 0x1043e7e4, Prize::annual, -0x6c58, 0, 7000, 4500, 0, 0, 1},
    {0x1043e7f4, 0x1043e83c, Prize::annual, -0x6c5c, 0, 6500, 3500, 0, 0, 1},
    {0x1043e84c, 0x1043e894, Prize::annual, -0x6c60, 0, 5000, 2000, 1, 0, 1},
    {0x1043e8a4, 0x1043e8ec, Prize::annual, -0x6c64, 0, 5000, 1500, 0, 0, 1},
    {0x1043e8fc, 0x1043e944, Prize::annual, -0x6c68, 0, 0, 0, 0, 0, 1},
    {0x1043e954, 0x1043e998, Prize::team, -0x6e64, -0x67b0, 0, 0, 1, 0, 1},
    {0x1043e9a8, 0x1043e9ec, Prize::team, -0x70d8, -0x67b0, 0, 0, 1, 0, 1},
    {0x1043e9fc, 0x1043ea44, Prize::annual, -0x6c6c, -0x67b0, 6000, 2000, 1, 0, 1},
    {0x1043ea54, 0x1043ea9c, Prize::annual, -0x6c70, -0x67b0, 6000, 2500, 1, 0, 1},
    {0x1043eaac, 0x1043eaf4, Prize::annual, -0x6c74, -0x67b0, 5500, 1500, 1, 0, 1},
    {0x1043eb04, 0x1043eb48, Prize::team, -0x6e68, -0x67b4, 0, 0, 1, 0, 1},
    {0x1043eb58, 0x1043eb9c, Prize::team, -0x70dc, -0x67b4, 0, 0, 1, 0, 1},
    {0x1043ebac, 0x1043ebf4, Prize::annual, -0x6c78, -0x67b4, 4500, 1000, 1, 0, 1},
    {0x1043ec04, 0x1043ec4c, Prize::annual, -0x6c7c, -0x67b4, 4500, 1500, 1, 0, 1},
    {0x1043ec5c, 0x1043eca4, Prize::annual, -0x6c80, -0x67b4, 4000, 500, 1, 0, 1},
    {0x1043ecb4, 0x1043ecf8, Prize::team, -0x70e8, -0x67b8, 0, 0, 1, 0, 1},
    {0x1043ed08, 0x1043ed4c, Prize::team, -0x70ec, -0x67b8, 0, 0, 1, 0, 1},
    {0x1043ed5c, 0x1043eda4, Prize::annual, -0x70f4, -0x67b8, 4500, 1000, 1, 0, 1},
    {0x1043edb4, 0x1043edfc, Prize::annual, -0x70e0, -0x67b8, 1500, 700, 1, 0, 1},
    {0x1043ee0c, 0x1043ee50, Prize::annual, -0x70e4, -0x67b8, 1000, 500, 1, 0, 1},
};

inline constexpr RegistrationFrame germanyFrame{
    0x1043f4b0, 0xa0, 29, 30, 28, 31, 27, 22, 23, 0x1043f504, 120, 0x13, 0x58,
    {{{5, -0x7b80}, {24, -0x673c}, {25, -0x6738}, {22, -0x7ba8}, {23, -0x4a4c}}}, 26};
inline constexpr AwardSpec germanyAwards[]{
    {0x1043f574, 0x1043f5bc, Prize::annual, -0x6de8, 0, 6000, 2000, 1, 0, 1},
    {0x1043f5cc, 0x1043f614, Prize::annual, -0x6dec, 0, 6500, 2000, 1, 0, 1},
    {0x1043f624, 0x1043f66c, Prize::annual, -0x6df0, 0, 6500, 2000, 1, 0, 1},
    {0x1043f67c, 0x1043f6c4, Prize::annual, -0x6df4, 0, 6500, 2000, 1, 0, 1},
    {0x1043f6d4, 0x1043f71c, Prize::annual, -0x6df8, 0, 7000, 2500, 1, 0, 1},
    {0x1043f72c, 0x1043f774, Prize::annual, -0x6c84, 0, 7500, 2500, 1, 0, 1},
    {0x1043f784, 0x1043f7c8, Prize::team, -0x6e5c, -0x6738, 0, 0, 1, 2, 1},
    {0x1043f7d8, 0x1043f824, Prize::monthly, -0x6c88, -0x6738, 6000, 2000, 7, 4, 1},
    {0x1043f834, 0x1043f878, Prize::annual, -0x6d78, -0x6738, 6000, 2000, 1, 0, 0},
    {0x1043f888, 0x1043f8d0, Prize::annual, -0x6dfc, -0x6738, 5000, 2000, 1, 1, 1},
    {0x1043f8e0, 0x1043f924, Prize::team, -0x6e60, -0x673c, 0, 0, 1, 2, 1},
    {0x1043f934, 0x1043f980, Prize::monthly, -0x6c8c, -0x673c, 4500, 1000, 7, 4, 1},
    {0x1043f990, 0x1043f9d4, Prize::annual, -0x6d7c, -0x673c, 4500, 1000, 1, 0, 0},
    {0x1043f9e4, 0x1043fa28, Prize::annual, -0x6e8c, -0x673c, 3000, 1000, 1, 1, 1},
};

inline constexpr RegistrationFrame hollandFrame{
    0x1043ff00, 0x90, 26, 27, 29, 28, 0, 24, 25, 0x1043ff44, 103, 0x13, 0x50,
    {{{30, -0x6758}, {31, -0x6754}, {24, -0x7ba8}, {25, -0x4a48}}}};
inline constexpr AwardSpec hollandAwards[]{
    {0x1043ffb4, 0x1043fff8, Prize::annual, -0x6d80, 0, 6000, 1500, 1, 0, 0},
    {0x10440008, 0x10440050, Prize::annual, -0x6c90, 0, 5000, 1500, 0, 0, 1},
    {0x10440060, 0x104400a8, Prize::annual, -0x6c94, 0, 6000, 2500, 0, 0, 1},
    {0x104400b8, 0x104400fc, Prize::team, -0x6e54, -0x6754, 0, 0, 1, 0, 1},
    {0x1044010c, 0x10440154, Prize::annual, -0x6c98, -0x6754, 6000, 2500, 1, 0, 1},
    {0x10440164, 0x104401ac, Prize::annual, -0x6c9c, -0x6754, 6000, 2500, 1, 1, 1},
    {0x104401bc, 0x10440204, Prize::annual, -0x6ca0, -0x6754, 6000, 2500, 0, 0, 1},
    {0x10440214, 0x10440258, Prize::team, -0x6e58, -0x6758, 0, 0, 1, 0, 1},
    {0x10440268, 0x104402b0, Prize::annual, -0x6ca4, -0x6758, 4000, 1000, 1, 0, 1},
    {0x104402c0, 0x10440304, Prize::annual, -0x6cac, -0x6758, 4000, 1000, 0, 0, 1},
};

inline constexpr RegistrationFrame italyFrame{
    0x10440d30, 0xb0, 30, 28, 29, 31, 0, 18, 19, 0x10440da8, 155, 0x11, 0x50,
    {{{20, -0x6770}, {21, -0x676c}, {22, -0x6768}, {23, -0x6764}, {24, -0x6760}, {26, -0x675c},
      {25, -0x7488}, {18, -0x7ba8}, {19, -0x4a40}}}};
inline constexpr AwardSpec italyAwards[]{
    {0x10440e38, 0x10440e7c, Prize::team, -0x6e44, -0x7488, 0, 0, 1, 0, 1},
    {0x10440e8c, 0x10440ed0, Prize::team, -0x6efc, -0x7488, 6500, 2500, 1, 0, 1},
    {0x10440ee0, 0x10440f24, Prize::annual, -0x6d84, -0x7488, 7000, 2500, 1, 0, 0},
    {0x10440f34, 0x10440f7c, Prize::annual, -0x6cb4, -0x7488, 8500, 5000, 1, 0, 1},
    {0x10440f8c, 0x10440fd4, Prize::annual, -0x6cb0, -0x7488, 7500, 4000, 1, 0, 1},
    {0x10440fe4, 0x1044102c, Prize::annual, -0x6f18, -0x7488, 8000, 5000, 1, 1, 1, Archive::versioned},
    {0x1044103c, 0x10441084, Prize::annual, -0x6cc0, -0x7488, 7500, 5000, 1, 0, 1},
    {0x10441094, 0x104410dc, Prize::annual, -0x6cc4, -0x7488, 7500, 5000, 1, 0, 1},
    {0x104410ec, 0x10441134, Prize::annual, -0x6cb8, -0x7488, 7500, 5000, 1, 0, 1},
    {0x10441144, 0x1044118c, Prize::annual, -0x6cbc, -0x7488, 7500, 5000, 1, 0, 1},
    {0x1044119c, 0x104411e0, Prize::team, -0x6e48, -0x675c, 0, 0, 1, 0, 1},
    {0x104411f0, 0x10441234, Prize::team, -0x6f00, -0x675c, 3500, 1750, 1, 0, 1},
    {0x10441244, 0x10441288, Prize::annual, -0x6d88, -0x675c, 5000, 1500, 1, 0, 0},
    {0x10441298, 0x104412e0, Prize::annual, -0x6cc8, -0x675c, 6000, 2000, 1, 0, 1},
    {0x104412f0, 0x10441338, Prize::annual, -0x6f1c, -0x675c, 5500, 2000, 1, 1, 1, Archive::versioned},
    {0x10441348, 0x1044138c, Prize::team, -0x6e4c, -0x6760, 0, 0, 1, 0, 1},
    {0x1044139c, 0x104413e0, Prize::team, -0x6f04, -0x6760, 1500, 750, 1, 0, 1},
    {0x104413f0, 0x10441434, Prize::annual, -0x6d8c, -0x6760, 3000, 1000, 1, 0, 0},
    {0x10441444, 0x1044148c, Prize::annual, -0x6ccc, -0x6760, 4500, 1500, 1, 0, 1},
    {0x1044149c, 0x104414e4, Prize::annual, -0x6f20, -0x6760, 2000, 1000, 1, 1, 1, Archive::versioned},
    {0x104414f4, 0x10441538, Prize::team, -0x6e50, -0x6764, 0, 0, 1, 0, 1},
    {0x10441548, 0x1044158c, Prize::team, -0x6f08, -0x6764, 1500, 750, 1, 0, 1},
    {0x1044159c, 0x104415e0, Prize::annual, -0x6d90, -0x6764, 3000, 1000, 1, 0, 0},
    {0x104415f0, 0x10441638, Prize::annual, -0x6cd0, -0x6764, 4500, 1500, 1, 0, 1},
    {0x10441648, 0x10441690, Prize::annual, -0x6f24, -0x6764, 2000, 1000, 1, 1, 1, Archive::versioned},
    {0x104416b0, 0x104416f4, Prize::team, -0x6eac, -0x6768, 0, 0, 1, 0, 1},
    {0x10441704, 0x10441748, Prize::team, -0x6f0c, -0x6768, 500, 250, 1, 0, 1},
    {0x10441758, 0x1044179c, Prize::annual, -0x6ea4, -0x6768, 3000, 1000, 1, 0, 0},
    {0x104417ac, 0x104417f4, Prize::annual, -0x6ea8, -0x6768, 4500, 1500, 1, 0, 1},
    {0x10441804, 0x1044184c, Prize::annual, -0x6f28, -0x6768, 1000, 500, 1, 1, 1, Archive::versioned},
    {0x1044185c, 0x104418a0, Prize::team, -0x6ec4, -0x676c, 0, 0, 1, 0, 1},
    {0x104418b0, 0x104418f4, Prize::team, -0x6f10, -0x676c, 500, 250, 1, 0, 1},
    {0x10441904, 0x10441948, Prize::annual, -0x6eb0, -0x676c, 3000, 1000, 1, 0, 0},
    {0x10441958, 0x104419a0, Prize::annual, -0x6eb4, -0x676c, 4500, 1500, 1, 0, 1},
    {0x104419b0, 0x104419f8, Prize::annual, -0x6f2c, -0x676c, 1000, 500, 1, 1, 1, Archive::versioned},
    {0x10441a08, 0x10441a4c, Prize::team, -0x6ed0, -0x6770, 0, 0, 1, 0, 1},
    {0x10441a5c, 0x10441aa0, Prize::team, -0x6f14, -0x6770, 500, 250, 1, 0, 1},
    {0x10441ab0, 0x10441af4, Prize::annual, -0x6ec8, -0x6770, 3000, 1000, 1, 0, 0},
    {0x10441b04, 0x10441b4c, Prize::annual, -0x6ecc, -0x6770, 4500, 1500, 1, 0, 1},
    {0x10441b5c, 0x10441ba0, Prize::annual, -0x6f30, -0x6770, 1000, 500, 1, 1, 1, Archive::versioned},
};

inline constexpr RegistrationFrame japanFrame{
    0x10442360, 0x90, 26, 27, 29, 28, 0, 24, 25, 0x104423a4, 102, 0x11, 0x50,
    {{{30, -0x6930}, {31, -0x683c}, {24, -0x7ba8}, {25, -0x4a3c}}}};
inline constexpr AwardSpec japanAwards[]{
    {0x10442414, 0x10442458, Prize::annual, -0x6dd8, 0, 5000, 0, 0, 0, 0},
    {0x10442468, 0x104424b0, Prize::annual, -0x6dcc, 0, 5500, 1500, 0, 0, 1},
    {0x104424c0, 0x10442508, Prize::annual, -0x6dd0, 0, 5000, 500, 0, 0, 1},
    {0x10442518, 0x10442560, Prize::annual, -0x6dd4, 0, 3000, 100, 0, 0, 1},
    {0x10442570, 0x104425b4, Prize::team, -0x6e2c, -0x683c, 2000, 0, 1, 0, 1},
    {0x104425c4, 0x10442608, Prize::team, -0x6ddc, -0x683c, 3000, 100, 0, 0, 1},
    {0x10442618, 0x1044265c, Prize::team, -0x6e30, -0x6930, 1000, 0, 1, 0, 1},
    {0x1044266c, 0x104426ac, Prize::team, -0x6eb8, -0x6930, 1500, 50, 0, 0, 1},
};

inline constexpr RegistrationFrame norwayFrame{
    0x10446ef0, 0xc0, 30, 26, 29, 31, 28, 17, 18, 0x10446f54, 122, 0x12, 0x58,
    {{{5, -0x7b80}, {19, -0x6f40}, {20, -0x6f3c}, {24, -0x6898}, {21, -0x6f38}, {22, -0x6f34},
      {25, -0x6894}, {23, -0x7b74}, {17, -0x7ba8}, {18, -0x4a14}}}};
inline constexpr AwardSpec norwayAwards[]{
    {0x10446fe0, 0x10447028, Prize::annual, -0x6cd4, 0, 6000, 2250, 0, 0, 1},
    {0x10447038, 0x10447080, Prize::annual, -0x6cd8, 0, 4000, 1000, 0, 0, 1},
    {0x10447090, 0x104470d8, Prize::annual, -0x6cdc, 0, 4000, 1000, 0, 0, 1},
    {0x104470e8, 0x10447130, Prize::annual, -0x6ce0, 0, 4000, 1500, 0, 0, 1},
    {0x10447140, 0x10447188, Prize::annual, -0x6ce4, 0, 4000, 1750, 0, 0, 1},
    {0x10447198, 0x104471d8, Prize::team, -0x6ce8, -0x6894, 3000, 500, 0, 1, 1},
    {0x10447208, 0x1044724c, Prize::annual, 0, 0, 0, 0, 0, 0, 1, Archive::versioned},
    {0x10447274, 0x104472b8, Prize::annual, 0, 0, 0, 0, 0, 0, 1, Archive::versioned},
    {0x104472e0, 0x10447328, Prize::monthly, -0x6f34, -0x6894, 3000, 1500, 3, 9, 0, Archive::fresh},
    {0x10447338, 0x10447384, Prize::monthly, -0x6f38, -0x6894, 3000, 1500, 3, 9, 1, Archive::fresh},
    {0x10447398, 0x104473e0, Prize::monthly, -0x6f34, -0x6894, 3000, 1500, 3, 9, 0, Archive::versioned},
    {0x104473f0, 0x10447438, Prize::monthly, -0x6f38, -0x6894, 3000, 1500, 3, 9, 1, Archive::versioned},
    {0x10447448, 0x10447488, Prize::team, -0x6cec, -0x6898, 1000, 100, 0, 1, 1},
    {0x104474b8, 0x104474fc, Prize::annual, 0, 0, 0, 0, 0, 0, 1, Archive::versioned},
    {0x10447524, 0x10447568, Prize::annual, 0, 0, 0, 0, 0, 0, 1, Archive::versioned},
    {0x10447590, 0x104475d8, Prize::monthly, -0x6f3c, -0x6898, 1500, 750, 3, 9, 0, Archive::fresh},
    {0x104475e8, 0x10447630, Prize::monthly, -0x6f40, -0x6898, 1000, 500, 3, 9, 1, Archive::fresh},
    {0x10447644, 0x1044768c, Prize::monthly, -0x6f3c, -0x6898, 1500, 750, 3, 9, 0, Archive::versioned},
    {0x1044769c, 0x104476e0, Prize::monthly, -0x6f40, -0x6898, 1000, 500, 3, 9, 1, Archive::versioned},
};

inline constexpr RegistrationFrame portugalFrame{
    0x10447bb0, 0x90, 27, 28, 30, 29, 0, 24, 25, 0x10447bf4, 104, 0x14, 0x50,
    {{{31, -0x67f4}, {26, -0x67f0}, {24, -0x7ba8}, {25, -0x4a10}}}};
inline constexpr AwardSpec portugalAwards[]{
    {0x10447c64, 0x10447ca8, Prize::team, -0x6e24, -0x67f0, 0, 0, 1, 0, 1},
    {0x10447cb8, 0x10447d00, Prize::annual, -0x6e80, -0x67f0, 5000, 1750, 1, 0, 1},
    {0x10447d10, 0x10447d58, Prize::annual, -0x6cf0, -0x67f0, 5000, 1500, 1, 0, 1},
    {0x10447d68, 0x10447db0, Prize::annual, -0x6cf4, -0x67f0, 5000, 2000, 1, 1, 1},
    {0x10447dc0, 0x10447e04, Prize::team, -0x6e1c, -0x67f0, 4500, 1500, 1, 0, 1},
    {0x10447e14, 0x10447e58, Prize::annual, -0x6f44, -0x67f0, 6000, 3000, 1, 0, 0},
    {0x10447e68, 0x10447eac, Prize::team, -0x6e28, -0x67f4, 0, 0, 1, 0, 1},
    {0x10447ebc, 0x10447f04, Prize::annual, -0x6cf8, -0x67f4, 2500, 500, 1, 0, 1},
    {0x10447f14, 0x10447f5c, Prize::annual, -0x6e84, -0x67f4, 2500, 500, 1, 0, 1},
    {0x10447f6c, 0x10447fb4, Prize::annual, -0x6e88, -0x67f4, 2500, 750, 1, 1, 1},
    {0x10447fc4, 0x10448008, Prize::team, -0x6e20, -0x67f4, 2200, 750, 1, 0, 1},
    {0x10448018, 0x10448058, Prize::annual, -0x6f48, -0x67f4, 3000, 1500, 1, 0, 0},
};

inline constexpr RegistrationFrame scotlandFrame{
    0x10448500, 0xb0, 30, 29, 28, 31, 27, 20, 21, 0x1044855c, 136, 0x14, 0x58,
    {{{5, -0x7b80}, {22, -0x67cc}, {23, -0x67c8}, {25, -0x67c4}, {24, -0x67c0}, {20, -0x7ba8},
      {21, -0x4a0c}}}, 26};
inline constexpr AwardSpec scotlandAwards[]{
    {0x104485cc, 0x10448614, Prize::annual, -0x6bfc, 0, 6000, 2000, 1, 0, 1},
    {0x10448624, 0x1044866c, Prize::annual, -0x6d3c, 0, 5000, 1500, 1, 1, 1},
    {0x1044867c, 0x104486c4, Prize::annual, -0x6c00, 0, 4000, 1000, 1, 0, 1},
    {0x104486d4, 0x10448718, Prize::team, -0x6c14, -0x67c0, 2000, 0, 1, 0, 1},
    {0x10448728, 0x10448774, Prize::monthly, -0x6d98, -0x67c0, 3000, 1000, 7, 4, 0},
    {0x10448784, 0x104487d0, Prize::monthly, -0x6c04, -0x67c0, 3500, 500, 7, 4, 1},
    {0x104487e0, 0x1044882c, Prize::monthly, -0x6d40, -0x67c0, 2500, 0, 7, 4, 1},
    {0x1044883c, 0x10448880, Prize::annual, -0x6d94, -0x67c0, 5000, 1500, 1, 0, 0},
    {0x10448890, 0x104488d4, Prize::team, -0x6d2c, -0x67c0, 4000, 500, 1, 0, 1},
    {0x104488e4, 0x10448928, Prize::team, -0x6c18, -0x67c4, 1000, 0, 1, 0, 1},
    {0x10448938, 0x10448984, Prize::monthly, -0x6da0, -0x67c4, 2000, 0, 7, 4, 0},
    {0x10448994, 0x104489e0, Prize::monthly, -0x6c08, -0x67c4, 1500, 0, 7, 4, 1},
    {0x104489f0, 0x10448a3c, Prize::monthly, -0x6d44, -0x67c4, 1000, 0, 7, 4, 1},
    {0x10448a4c, 0x10448a90, Prize::annual, -0x6d9c, -0x67c4, 3000, 0, 1, 0, 0},
    {0x10448aa0, 0x10448ae4, Prize::team, -0x6d30, -0x67c4, 3000, 0, 1, 0, 1},
    {0x10448af4, 0x10448b38, Prize::team, -0x6c1c, -0x67c8, 0, 0, 1, 0, 1},
    {0x10448b48, 0x10448b94, Prize::monthly, -0x6da8, -0x67c8, 500, 0, 7, 4, 0},
    {0x10448ba4, 0x10448bf0, Prize::monthly, -0x6c0c, -0x67c8, 500, 0, 7, 4, 1},
    {0x10448c00, 0x10448c4c, Prize::monthly, -0x6d48, -0x67c8, 200, 0, 7, 4, 1},
    {0x10448c5c, 0x10448ca0, Prize::annual, -0x6da4, -0x67c8, 1000, 0, 1, 0, 0},
    {0x10448cb0, 0x10448cf4, Prize::team, -0x6d34, -0x67c8, 1000, 0, 1, 0, 1},
    {0x10448d04, 0x10448d48, Prize::team, -0x6c20, -0x67cc, 0, 0, 1, 0, 1},
    {0x10448d58, 0x10448da4, Prize::monthly, -0x6db0, -0x67cc, 200, 0, 7, 4, 0},
    {0x10448db4, 0x10448e00, Prize::monthly, -0x6c10, -0x67cc, 200, 0, 7, 4, 1},
    {0x10448e10, 0x10448e5c, Prize::monthly, -0x6d4c, -0x67cc, 100, 0, 7, 4, 1},
    {0x10448e6c, 0x10448eb0, Prize::annual, -0x6dac, -0x67cc, 500, 0, 1, 0, 0},
    {0x10448ec0, 0x10448f00, Prize::team, -0x6d38, -0x67cc, 500, 0, 1, 0, 1},
};

inline constexpr RegistrationFrame spainFrame{
    0x104497d0, 0x90, 26, 27, 29, 28, 0, 24, 25, 0x10449814, 102, 0x11, 0x50,
    {{{30, -0x680c}, {31, -0x6808}, {24, -0x7ba8}, {25, -0x4a08}}}};
inline constexpr AwardSpec spainAwards[]{
    {0x10449884, 0x104498c8, Prize::annual, -0x6db4, 0, 6000, 2500, 1, 0, 0},
    {0x104498d8, 0x10449920, Prize::annual, -0x6d00, 0, 8000, 4500, 1, 0, 1},
    {0x10449930, 0x10449974, Prize::team, -0x6e3c, -0x6808, 0, 0, 1, 0, 1},
    {0x10449984, 0x104499cc, Prize::annual, -0x6d04, -0x6808, 8000, 5500, 1, 1, 1},
    {0x104499dc, 0x10449a24, Prize::annual, -0x6cfc, -0x6808, 6000, 3000, 1, 0, 1},
    {0x10449a34, 0x10449a78, Prize::team, -0x6e40, -0x680c, 0, 0, 1, 0, 1},
    {0x10449a88, 0x10449ad0, Prize::annual, -0x6ec0, -0x680c, 4000, 2700, 1, 1, 1},
    {0x10449ae0, 0x10449b24, Prize::annual, -0x6ebc, -0x680c, 3000, 1500, 1, 0, 1},
};

inline constexpr RegistrationFrame swedenFrame{
    0x10449ea0, 0x90, 27, 28, 30, 29, 0, 25, 26, 0x10449ee0, 104, 0x12, 0x50,
    {{{31, -0x67d0}, {25, -0x7ba8}, {26, -0x4a04}}}};
inline constexpr AwardSpec swedenAwards[]{
    {0x10449f50, 0x10449f94, Prize::annual, -0x6db8, 0, 4000, 500, 1, 0, 0},
    {0x10449fa4, 0x10449fec, Prize::annual, -0x6d08, 0, 5000, 2500, 1, 0, 1},
    {0x10449ffc, 0x1044a044, Prize::annual, -0x6d10, 0, 4500, 2500, 1, 0, 1},
    {0x1044a054, 0x1044a09c, Prize::annual, -0x6e90, 0, 3000, 1000, 1, 0, 1},
    {0x1044a0ac, 0x1044a0f4, Prize::annual, -0x6e94, 0, 3000, 1000, 1, 0, 1},
    {0x1044a104, 0x1044a14c, Prize::annual, -0x6ea0, 0, 300, 1000, 1, 0, 1},
    {0x1044a15c, 0x1044a1a4, Prize::annual, -0x6e98, 0, 3000, 100, 1, 0, 1},
    {0x1044a1b4, 0x1044a1f8, Prize::team, -0x6e34, -0x67d0, 1000, 0, 1, 0, 1},
    {0x1044a208, 0x1044a250, Prize::annual, -0x6d0c, -0x67d0, 5000, 2500, 1, 1, 1},
    {0x1044a260, 0x1044a2a4, Prize::team, -0x6e38, -0x67d4, 500, 0, 1, 0, 1},
};

inline constexpr RegistrationFrame usaFrame{
    0x1044c210, 0xa0, 27, 28, 30, 29, 24, 25, 26, 0x1044c258, 112, 0xf, 0x58,
    {{{5, -0x7b80}, {31, -0x7b70}, {25, -0x7ba8}, {26, -0x49f8}}}};
inline constexpr AwardSpec usaAwards[]{
    {0x1044c2c8, 0x1044c314, Prize::monthly, -0x6d28, -0x7b70, 3000, 0, 3, 10, 1},
    {0x1044c324, 0x1044c368, Prize::annual, -0x6dbc, -0x7b70, 5000, 0, 0, 0, 0},
    {0x1044c378, 0x1044c3c0, Prize::annual, -0x6d20, -0x7b70, 5000, 500, 0, 1, 1},
    {0x1044c3d0, 0x1044c418, Prize::annual, -0x6d14, -0x7b70, 5000, 500, 0, 0, 1},
    {0x1044c428, 0x1044c470, Prize::annual, -0x6d18, -0x7b70, 5000, 500, 0, 0, 1},
    {0x1044c480, 0x1044c4c8, Prize::annual, -0x6d1c, -0x7b70, 4000, 500, 0, 0, 1},
    {0x1044c4d8, 0x1044c518, Prize::team, -0x6d24, -0x7b70, 3500, 100, 0, 0, 1},
};

inline constexpr RegistrationFrame australiaFrame{
    0x106ae140, 0xa0, 25, 26, 28, 27, 30, 23, 24, 0x106ae190, 116, 0x15, 0x58,
    {{{5, -0x7b80}, {31, -0x7a44}, {23, -0x7ba8}, {24, -0x41b0}}}, 29};
inline constexpr AwardSpec australiaAwards[]{
    {0x106ae200, 0x106ae244, Prize::team, -0x6ffc, -0x7a44, 1000, 500, 1, 0, 1},
    {0x106ae254, 0x106ae2a0, Prize::monthly, -0x7000, -0x7a44, 1500, 700, 9, 4, 0},
    {0x106ae2b0, 0x106ae2fc, Prize::monthly, -0x7004, -0x7a44, 1000, 500, 9, 4, 1},
    {0x106ae30c, 0x106ae358, Prize::monthly, -0x7008, -0x7a44, 800, 400, 9, 4, 1},
    {0x106ae368, 0x106ae3b0, Prize::annual, -0x700c, -0x7a44, 2000, 1000, 1, 0, 1},
    {0x106ae3c0, 0x106ae408, Prize::annual, -0x7010, -0x7a44, 1500, 750, 1, 0, 1},
    {0x106ae418, 0x106ae460, Prize::annual, -0x7014, -0x7a44, 1500, 750, 1, 0, 1},
    {0x106ae470, 0x106ae4b8, Prize::annual, -0x7018, -0x7a44, 1500, 750, 1, 1, 1},
    {0x106ae4c8, 0x106ae508, Prize::annual, -0x701c, -0x7a44, 1500, 750, 1, 0, 0},
};

inline constexpr RegistrationFrame croatiaFrame{
    0x106ae940, 0xa0, 25, 26, 28, 27, 0, 23, 24, 0x106ae988, 104, 0x13, 0x50,
    {{{29, -0x6a48}, {30, -0x6a44}, {31, -0x6a40}, {23, -0x7ba8}, {24, -0x41ac}}}};
inline constexpr AwardSpec croatiaAwards[]{
    {0x106ae9f8, 0x106aea3c, Prize::team, -0x6fdc, -0x6a40, 0, 0, 1, 2, 1},
    {0x106aea4c, 0x106aea94, Prize::annual, -0x6fd8, -0x6a40, 1500, 800, 1, 0, 1},
    {0x106aeaa4, 0x106aeaec, Prize::annual, -0x6fe0, -0x6a40, 1200, 600, 1, 1, 1},
    {0x106aeafc, 0x106aeb40, Prize::team, -0x6fe8, -0x6a44, 0, 0, 1, 2, 1},
    {0x106aeb50, 0x106aeb98, Prize::annual, -0x6fe4, -0x6a44, 700, 400, 1, 0, 1},
    {0x106aeba8, 0x106aebf0, Prize::annual, -0x6fec, -0x6a44, 700, 400, 1, 1, 1},
    {0x106aec00, 0x106aec44, Prize::team, -0x6ff4, -0x6a48, 0, 0, 1, 2, 1},
    {0x106aec54, 0x106aec9c, Prize::annual, -0x6ff0, -0x6a48, 700, 400, 1, 0, 1},
    {0x106aecac, 0x106aecf0, Prize::annual, -0x6ff8, -0x6a48, 700, 400, 1, 1, 1},
};

inline constexpr RegistrationFrame finlandFrame{
    0x106af0c0, 0xa0, 29, 30, 28, 31, 27, 23, 24, 0x106af10c, 121, 0x13, 0x58,
    {{{5, -0x7b80}, {26, -0x699c}, {25, -0x698c}, {23, -0x7ba8}, {24, -0x41a8}}}};
inline constexpr AwardSpec finlandAwards[]{
    {0x106af17c, 0x106af1c4, Prize::annual, -0x6f4c, 0, 3000, 1500, 0, 0, 1},
    {0x106af1d4, 0x106af21c, Prize::annual, -0x6f50, 0, 1500, 1000, 0, 0, 1},
    {0x106af22c, 0x106af274, Prize::annual, -0x6f54, 0, 1000, 500, 0, 0, 1},
    {0x106af284, 0x106af2c8, Prize::annual, -0x6f58, 0, 2000, 1000, 0, 0, 0},
    {0x106af2d8, 0x106af320, Prize::annual, -0x6f5c, -0x698c, 2500, 1250, 0, 1, 1},
    {0x106af330, 0x106af37c, Prize::monthly, -0x6f60, -0x698c, 1000, 500, 4, 9, 1},
    {0x106af38c, 0x106af3d8, Prize::monthly, -0x7100, -0x698c, 1000, 500, 4, 9, 0},
    {0x106af3e8, 0x106af42c, Prize::team, -0x6f64, -0x698c, 0, 0, 0, 0, 1},
    {0x106af43c, 0x106af480, Prize::team, -0x6f68, -0x698c, 0, 0, 0, 0, 1},
    {0x106af490, 0x106af4d8, Prize::annual, -0x6f6c, -0x699c, 1200, 600, 0, 1, 1},
    {0x106af4e8, 0x106af534, Prize::monthly, -0x70fc, -0x699c, 500, 200, 4, 9, 1},
    {0x106af544, 0x106af590, Prize::monthly, -0x7104, -0x699c, 500, 200, 4, 9, 0},
    {0x106af5a0, 0x106af5e4, Prize::team, -0x6f70, -0x699c, 0, 0, 0, 0, 1},
    {0x106af5f4, 0x106af634, Prize::team, -0x6f74, -0x699c, 0, 0, 0, 0, 1},
};

inline constexpr RegistrationFrame greeceFrame{
    0x106afb30, 0x90, 26, 27, 29, 28, 0, 24, 25, 0x106afb74, 104, 0x12, 0x50,
    {{{30, -0x6a10}, {31, -0x6a0c}, {24, -0x7ba8}, {25, -0x41a4}}}};
inline constexpr AwardSpec greeceAwards[]{
    {0x106afbe4, 0x106afc2c, Prize::annual, -0x7020, 0, 4000, 2000, 1, 0, 1},
    {0x106afc3c, 0x106afc84, Prize::annual, -0x7024, 0, 4000, 2000, 1, 0, 1},
    {0x106afc94, 0x106afcd8, Prize::team, -0x7028, -0x6a0c, 0, 0, 1, 0, 1},
    {0x106afce8, 0x106afd30, Prize::annual, -0x702c, -0x6a0c, 2000, 1000, 1, 0, 1},
    {0x106afd40, 0x106afd84, Prize::annual, -0x7030, -0x6a0c, 2000, 1000, 1, 0, 0},
    {0x106afd94, 0x106afddc, Prize::annual, -0x7034, -0x6a0c, 2000, 1000, 1, 1, 1},
    {0x106afdec, 0x106afe30, Prize::team, -0x7038, -0x6a10, 0, 0, 1, 0, 1},
    {0x106afe40, 0x106afe88, Prize::annual, -0x703c, -0x6a10, 1000, 500, 1, 0, 1},
    {0x106afe98, 0x106afedc, Prize::annual, -0x7040, -0x6a10, 1000, 500, 1, 0, 0},
    {0x106afeec, 0x106aff30, Prize::annual, -0x7044, -0x6a10, 1000, 500, 1, 1, 1},
};

inline constexpr RegistrationFrame irelandFrame{
    0x106b0350, 0xa0, 30, 29, 28, 31, 27, 22, 23, 0x106b03a4, 127, 0x13, 0x58,
    {{{5, -0x7b80}, {24, -0x69b4}, {26, -0x69b0}, {22, -0x7ba8}, {23, -0x41a0}}}, 25};
inline constexpr AwardSpec irelandAwards[]{
    {0x106b0414, 0x106b045c, Prize::annual, -0x6f78, 0, 3000, 1500, 1, 0, 1},
    {0x106b046c, 0x106b04b4, Prize::annual, -0x6f7c, 0, 1500, 750, 1, 0, 1},
    {0x106b04c4, 0x106b050c, Prize::annual, -0x707c, 0, 0, 0, 1, 0, 1},
    {0x106b051c, 0x106b0568, Prize::monthly, -0x70f0, 0, 3000, 1500, 8, 3, 1},
    {0x106b0578, 0x106b05bc, Prize::team, -0x6f80, -0x69b0, 1000, 500, 1, 0, 1},
    {0x106b05cc, 0x106b0614, Prize::annual, -0x6f84, -0x69b0, 1500, 750, 1, 0, 1},
    {0x106b0624, 0x106b066c, Prize::annual, -0x6f88, -0x69b0, 500, 250, 1, 0, 1},
    {0x106b067c, 0x106b06c4, Prize::annual, -0x70b4, -0x69b0, 500, 250, 1, 1, 1},
    {0x106b06d4, 0x106b0718, Prize::team, -0x6f8c, -0x69b0, 1500, 750, 1, 0, 1},
    {0x106b0728, 0x106b076c, Prize::annual, -0x6fa0, -0x69b0, 2500, 1200, 1, 0, 0},
    {0x106b077c, 0x106b07c8, Prize::monthly, -0x6fa4, -0x69b0, 2000, 1000, 8, 3, 0},
    {0x106b07d8, 0x106b081c, Prize::team, -0x6f90, -0x69b4, 500, 250, 1, 0, 1},
    {0x106b082c, 0x106b0874, Prize::annual, -0x6f94, -0x69b4, 750, 400, 1, 0, 1},
    {0x106b0884, 0x106b08cc, Prize::annual, -0x6f98, -0x69b4, 300, 150, 1, 0, 1},
    {0x106b08dc, 0x106b0924, Prize::annual, -0x70b8, -0x69b4, 500, 250, 1, 1, 1},
    {0x106b0934, 0x106b0978, Prize::team, -0x6f9c, -0x69b4, 500, 250, 1, 0, 1},
    {0x106b0988, 0x106b09cc, Prize::annual, -0x6fa8, -0x69b4, 1000, 500, 1, 0, 0},
    {0x106b09dc, 0x106b0a24, Prize::monthly, -0x6fac, -0x69b4, 1000, 500, 8, 3, 0},
};

inline constexpr RegistrationFrame northernIrelandFrame{
    0x106b1090, 0xa0, 28, 29, 31, 30, 27, 22, 23, 0x106b10e4, 122, 0x1c, 0x58,
    {{{5, -0x7b80}, {25, -0x6a50}, {24, -0x6a4c}, {22, -0x7ba8}, {23, -0x419c}}}, 26};
inline constexpr AwardSpec northernIrelandAwards[]{
    {0x106b1154, 0x106b119c, Prize::annual, -0x7080, 0, 3000, 1500, 1, 0, 1},
    {0x106b11ac, 0x106b11f0, Prize::team, -0x7084, -0x6a4c, 1000, 500, 1, 0, 1},
    {0x106b1200, 0x106b1248, Prize::annual, -0x7088, -0x6a4c, 1500, 500, 1, 0, 1},
    {0x106b1258, 0x106b12a0, Prize::annual, -0x708c, -0x6a4c, 500, 250, 1, 0, 1},
    {0x106b12b0, 0x106b12f8, Prize::annual, -0x7090, -0x6a4c, 500, 250, 1, 1, 1},
    {0x106b1308, 0x106b134c, Prize::annual, -0x7094, -0x6a4c, 2500, 1200, 1, 0, 0},
    {0x106b135c, 0x106b13a8, Prize::monthly, -0x7098, -0x6a4c, 2000, 1000, 7, 3, 0},
    {0x106b13b8, 0x106b13fc, Prize::team, -0x709c, -0x6a50, 500, 250, 1, 0, 1},
    {0x106b140c, 0x106b1454, Prize::annual, -0x70a0, -0x6a50, 500, 200, 1, 0, 1},
    {0x106b1464, 0x106b14ac, Prize::annual, -0x70a4, -0x6a50, 500, 250, 1, 0, 1},
    {0x106b14bc, 0x106b1504, Prize::annual, -0x70a8, -0x6a50, 500, 250, 1, 1, 1},
    {0x106b1514, 0x106b1558, Prize::annual, -0x70ac, -0x6a50, 1000, 500, 1, 0, 0},
    {0x106b1568, 0x106b15b0, Prize::monthly, -0x70b0, -0x6a50, 500, 300, 7, 3, 0},
};

inline constexpr RegistrationFrame oldFinlandFrame{
    0x106b1b70, 0xa0, 28, 29, 31, 30, 25, 23, 24, 0x106b1bbc, 117, 0x17, 0x58,
    {{{5, -0x7b80}, {26, -0x699c}, {27, -0x698c}, {23, -0x7ba8}, {24, -0x4198}}}};
inline constexpr AwardSpec oldFinlandAwards[]{
    {0x106b1c2c, 0x106b1c74, Prize::annual, -0x6f4c, 0, 3000, 1500, 0, 0, 1},
    {0x106b1c84, 0x106b1ccc, Prize::annual, -0x6f50, 0, 1500, 1000, 0, 0, 1},
    {0x106b1cdc, 0x106b1d24, Prize::annual, -0x6f54, 0, 1000, 500, 0, 0, 1},
    {0x106b1d34, 0x106b1d78, Prize::annual, -0x6f58, 0, 2000, 1000, 0, 0, 0},
    {0x106b1d88, 0x106b1dd0, Prize::annual, -0x6f5c, -0x698c, 2500, 1250, 0, 1, 1},
    {0x106b1de0, 0x106b1e2c, Prize::monthly, -0x6f60, -0x698c, 1000, 500, 4, 9, 1},
    {0x106b1e3c, 0x106b1e80, Prize::team, -0x6f64, -0x698c, 0, 0, 0, 0, 1},
    {0x106b1e90, 0x106b1ed4, Prize::team, -0x6f68, -0x698c, 0, 0, 0, 0, 1},
    {0x106b1ee4, 0x106b1f2c, Prize::annual, -0x6f6c, -0x699c, 1200, 600, 0, 1, 1},
    {0x106b1f3c, 0x106b1f80, Prize::team, -0x6f70, -0x699c, 0, 0, 0, 0, 1},
    {0x106b1f90, 0x106b1fd0, Prize::team, -0x6f74, -0x699c, 0, 0, 0, 0, 1},
};

inline constexpr RegistrationFrame oldFranceFrame{
    0x106b23d0, 0x90, 29, 30, 28, 31, 0, 24, 25, 0x106b2414, 107, 0x16, 0x50,
    {{{27, -0x67b4}, {26, -0x67b0}, {24, -0x7ba8}, {25, -0x4194}}}};
inline constexpr AwardSpec oldFranceAwards[]{
    {0x106b2484, 0x106b24c8, Prize::annual, -0x6d74, 0, 6000, 2500, 1, 0, 0},
    {0x106b24d8, 0x106b2520, Prize::annual, -0x6c58, 0, 7000, 4500, 0, 0, 1},
    {0x106b2530, 0x106b2578, Prize::annual, -0x6c5c, 0, 6500, 3500, 0, 0, 1},
    {0x106b2588, 0x106b25d0, Prize::annual, -0x6c60, 0, 5000, 2000, 1, 0, 1},
    {0x106b25e0, 0x106b2628, Prize::annual, -0x6c64, 0, 5000, 1500, 0, 0, 1},
    {0x106b2638, 0x106b2680, Prize::annual, -0x6c68, 0, 0, 0, 0, 0, 1},
    {0x106b2690, 0x106b26d4, Prize::team, -0x6e64, -0x67b0, 0, 0, 1, 0, 1},
    {0x106b26e4, 0x106b272c, Prize::annual, -0x6c6c, -0x67b0, 6000, 2000, 1, 0, 1},
    {0x106b273c, 0x106b2784, Prize::annual, -0x6c70, -0x67b0, 6000, 2500, 1, 0, 1},
    {0x106b2794, 0x106b27dc, Prize::annual, -0x6c74, -0x67b0, 5500, 1500, 1, 0, 1},
    {0x106b27ec, 0x106b2830, Prize::team, -0x6e68, -0x67b4, 0, 0, 1, 0, 1},
    {0x106b2840, 0x106b2888, Prize::annual, -0x6c78, -0x67b4, 4500, 1000, 1, 0, 1},
    {0x106b2898, 0x106b28e0, Prize::annual, -0x6c7c, -0x67b4, 4500, 1500, 1, 0, 1},
    {0x106b28f0, 0x106b2934, Prize::annual, -0x6c80, -0x67b4, 4000, 500, 1, 0, 1},
};

inline constexpr RegistrationFrame oldIrelandFrame{
    0x106b3450, 0xa0, 30, 29, 28, 31, 27, 22, 23, 0x106b34a4, 126, 0x17, 0x58,
    {{{5, -0x7b80}, {26, -0x69b4}, {25, -0x69b0}, {22, -0x7ba8}, {23, -0x418c}}}, 24};
inline constexpr AwardSpec oldIrelandAwards[]{
    {0x106b3514, 0x106b355c, Prize::annual, -0x6f78, 0, 3000, 1500, 1, 0, 1},
    {0x106b356c, 0x106b35b4, Prize::annual, -0x6f7c, 0, 1500, 750, 1, 0, 1},
    {0x106b35c4, 0x106b360c, Prize::annual, -0x707c, 0, 0, 0, 1, 0, 1},
    {0x106b361c, 0x106b3660, Prize::team, -0x6f80, -0x69b0, 1000, 500, 1, 0, 1},
    {0x106b3670, 0x106b36b8, Prize::annual, -0x6f84, -0x69b0, 1500, 750, 1, 0, 1},
    {0x106b36c8, 0x106b3710, Prize::annual, -0x6f88, -0x69b0, 500, 250, 1, 0, 1},
    {0x106b3720, 0x106b3768, Prize::annual, -0x70b4, -0x69b0, 500, 250, 1, 1, 1},
    {0x106b3778, 0x106b37bc, Prize::team, -0x6f8c, -0x69b0, 1500, 750, 1, 0, 1},
    {0x106b37cc, 0x106b3810, Prize::annual, -0x6fa0, -0x69b0, 2500, 1200, 1, 0, 0},
    {0x106b3820, 0x106b386c, Prize::monthly, -0x6fa4, -0x69b0, 2000, 1000, 8, 3, 0},
    {0x106b387c, 0x106b38c0, Prize::team, -0x6f90, -0x69b4, 500, 250, 1, 0, 1},
    {0x106b38d0, 0x106b3918, Prize::annual, -0x6f94, -0x69b4, 750, 400, 1, 0, 1},
    {0x106b3928, 0x106b3970, Prize::annual, -0x6f98, -0x69b4, 300, 150, 1, 0, 1},
    {0x106b3980, 0x106b39c8, Prize::annual, -0x70b8, -0x69b4, 500, 250, 1, 1, 1},
    {0x106b39d8, 0x106b3a1c, Prize::team, -0x6f9c, -0x69b4, 500, 250, 1, 0, 1},
    {0x106b3a2c, 0x106b3a70, Prize::annual, -0x6fa8, -0x69b4, 1000, 500, 1, 0, 0},
    {0x106b3a80, 0x106b3ac8, Prize::monthly, -0x6fac, -0x69b4, 1000, 500, 8, 3, 0},
};

inline constexpr RegistrationFrame polandFrame{
    0x106b4080, 0xa0, 25, 26, 29, 28, 30, 22, 23, 0x106b40d4, 107, 0x12, 0x58,
    {{{5, -0x7b80}, {31, -0x69fc}, {24, -0x7b58}, {22, -0x7ba8}, {23, -0x4188}}}, 27};
inline constexpr AwardSpec polandAwards[]{
    {0x106b4144, 0x106b4188, Prize::team, -0x6fb0, -0x7b58, 0, 0, 1, 0, 1},
    {0x106b4198, 0x106b41e0, Prize::annual, -0x6fb4, -0x7b58, 3000, 0, 1, 0, 1},
    {0x106b41f0, 0x106b4238, Prize::annual, -0x6fb8, -0x7b58, 2000, 0, 1, 0, 1},
    {0x106b4248, 0x106b428c, Prize::annual, -0x6fbc, -0x7b58, 2500, 1200, 1, 0, 0},
    {0x106b429c, 0x106b42e8, Prize::monthly, -0x6fc0, -0x7b58, 2000, 1000, 6, 4, 0},
    {0x106b42f8, 0x106b433c, Prize::team, -0x6fc4, -0x69fc, 0, 0, 1, 0, 1},
    {0x106b434c, 0x106b4394, Prize::annual, -0x6fc8, -0x69fc, 2000, 0, 1, 0, 1},
    {0x106b43a4, 0x106b43ec, Prize::annual, -0x6fcc, -0x69fc, 1000, 0, 1, 0, 1},
    {0x106b43fc, 0x106b4440, Prize::annual, -0x6fd0, -0x69fc, 1500, 1000, 1, 0, 0},
    {0x106b4450, 0x106b4498, Prize::monthly, -0x6fd4, -0x69fc, 1000, 500, 6, 4, 0},
};

inline constexpr RegistrationFrame russiaFrame{
    0x106b48a0, 0xa0, 25, 26, 28, 27, 29, 23, 24, 0x106b48ec, 105, 0x12, 0x58,
    {{{5, -0x7b80}, {30, -0x6ac8}, {31, -0x6acc}, {23, -0x7ba8}, {24, -0x4184}}}};
inline constexpr AwardSpec russiaAwards[]{
    {0x106b495c, 0x106b49a4, Prize::annual, -0x7060, 0, 4000, 2000, 0, 0, 1},
    {0x106b49b4, 0x106b49f8, Prize::team, -0x7064, -0x6acc, 0, 0, 0, 3, 1},
    {0x106b4a08, 0x106b4a4c, Prize::team, -0x7068, -0x6acc, 0, 0, 0, 3, 1},
    {0x106b4a5c, 0x106b4aa8, Prize::monthly, -0x706c, -0x6acc, 4000, 2000, 3, 10, 1},
    {0x106b4ab8, 0x106b4afc, Prize::team, -0x7070, -0x6ac8, 0, 0, 0, 3, 1},
    {0x106b4b0c, 0x106b4b50, Prize::team, -0x7074, -0x6ac8, 0, 0, 0, 3, 1},
    {0x106b4b60, 0x106b4ba8, Prize::monthly, -0x7078, -0x6ac8, 1000, 500, 3, 10, 1},
};

inline constexpr RegistrationFrame turkeyFrame{
    0x106b4f70, 0x90, 26, 27, 29, 28, 0, 24, 25, 0x106b4fb4, 100, 0x12, 0x50,
    {{{30, -0x6a78}, {31, -0x6a74}, {24, -0x7ba8}, {25, -0x4180}}}};
inline constexpr AwardSpec turkeyAwards[]{
    {0x106b5024, 0x106b506c, Prize::annual, -0x7048, 0, 3000, 1500, 0, 0, 1},
    {0x106b507c, 0x106b50c0, Prize::annual, -0x704c, 0, 2000, 1000, 0, 0, 0},
    {0x106b50d0, 0x106b5114, Prize::team, -0x7050, -0x6a74, 0, 0, 0, 0, 1},
    {0x106b5124, 0x106b5168, Prize::team, -0x7054, -0x6a74, 0, 0, 0, 0, 1},
    {0x106b5178, 0x106b51bc, Prize::team, -0x7058, -0x6a78, 0, 0, 0, 0, 1},
    {0x106b51cc, 0x106b520c, Prize::team, -0x705c, -0x6a78, 0, 0, 0, 0, 1},
};

inline constexpr RegistrationFrame walesFrame{
    0x106b5580, 0xa0, 25, 26, 28, 27, 30, 23, 24, 0x106b55d0, 113, 0x11, 0x58,
    {{{5, -0x7b80}, {31, -0x6ae8}, {23, -0x7ba8}, {24, -0x417c}}}, 29};
inline constexpr AwardSpec walesAwards[]{
    {0x106b5640, 0x106b5684, Prize::team, -0x70c0, -0x6ae8, 1000, 500, 1, 0, 1},
    {0x106b5694, 0x106b56dc, Prize::annual, -0x70c4, -0x6ae8, 1500, 500, 1, 0, 1},
    {0x106b56ec, 0x106b5734, Prize::annual, -0x70c8, -0x6ae8, 500, 250, 1, 0, 1},
    {0x106b5744, 0x106b578c, Prize::annual, -0x70cc, -0x6ae8, 500, 250, 1, 1, 1},
    {0x106b579c, 0x106b57e0, Prize::annual, -0x70d0, -0x6ae8, 2500, 1200, 1, 0, 0},
    {0x106b57f0, 0x106b5838, Prize::monthly, -0x70d4, -0x6ae8, 2000, 1000, 7, 3, 0},
};

} // namespace cm::aot::domestic_awards
