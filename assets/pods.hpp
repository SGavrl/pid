#pragma once
#include "../shared/ui.hpp"
namespace pid::art {
// Each shell has a shadow, midtone, lit edge, highlight and display phosphor.
struct Shell {
  Pixel shade, mid, sun, shine, led;
};
constexpr Shell pods[] = {
    {rgb(0x216869), rgb(0x42bd90), rgb(0x84ea9c), rgb(0xddffab), rgb(0x80ffd2)},
    {rgb(0xac5137), rgb(0xf19933), rgb(0xffcf51), rgb(0xffef9b), rgb(0xffda61)},
    {rgb(0x574296), rgb(0x9073cf), rgb(0xc3a1ff), rgb(0xefd4ff), rgb(0xe2bcff)},
    {rgb(0xa03451), rgb(0xe15058), rgb(0xff8363), rgb(0xffc599), rgb(0xff9b77)},
    {rgb(0x265a97), rgb(0x438fd6), rgb(0x64d8f8), rgb(0xc5ffff), rgb(0x81ecff)},
    {rgb(0xb34e80), rgb(0xe879a3), rgb(0xffa8c1), rgb(0xffeced), rgb(0xffb3d8)}};
// Rows run top to bottom, with the bottom of the shell at the anchor.
// Half widths, with deliberate differences in profile and weight.
constexpr uint8_t contours[6][23] = {
    {3, 6, 8, 9, 10, 11, 12, 12, 13, 13, 14, 14, 14, 14, 14, 14, 13, 13, 12, 11, 10, 8, 5},
    {0, 0, 5, 8, 10, 11, 12, 13, 14, 14, 15, 15, 15, 15, 15, 14, 14, 13, 12, 11, 9, 7, 4},
    {0, 0, 8, 10, 12, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 15, 14, 14, 13, 12, 11, 9, 6},
    {0, 0, 0, 0, 0, 7, 10, 12, 13, 14, 15, 15, 16, 16, 16, 16, 16, 15, 15, 14, 12, 10, 7},
    {0, 0, 4, 7, 9, 11, 12, 13, 14, 14, 15, 15, 15, 16, 16, 16, 16, 15, 14, 13, 11, 9, 6},
    {0, 0, 5, 8, 10, 12, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 13, 13, 12, 11, 9, 6}};
// a outline b shadow c midtone d light e glint f accent
// clang-format off
constexpr const char* sprig[]={
 "..........aaaaa","..aaaa...adddda","aacdddaaadcdda.","accedddadccda..",
 ".acccddaccaa...","..aaabccaa.....",".....aca.......",nullptr};
constexpr const char* wing[]={
 "....aaaa.", "...aeefea","..aeefffa",".aeefffa.","aefffaa..","affaa....","aaa......",nullptr};
constexpr const char* ear[]={
 "......aa",".....ada","....adda","...adfda","..adffda",".adfffda","adffffca","accbbbba",nullptr};
constexpr const char* pincer[]={
 ".aa...aa.", "adda.adca","adda.adda","acccacdda","acccdddda",".abccccba","..abbbba.","...aaa...",nullptr};
constexpr const char* fin[]={
 "........aa","aa.....ada","ada...adda","addaaacdda",".accccdca.", "..abccba..","...aca....","...aba....",nullptr};
constexpr const char* floppy[]={
 "..aaa..",".addda.","adeccda","adfccda","adfccda","adfccda","adfccda","adfccda","adcccca",".accba.",nullptr};
// Discrete frames for a rippling water spout and a blinking cursor.
constexpr int jets[6][3]={{2,1,0},{4,2,1},{6,4,3},{4,5,5},{2,4,6},{0,1,5}};
constexpr int hover[]={0,-1,-2,-2,-1,0,1,1};
} // namespace pid::art
