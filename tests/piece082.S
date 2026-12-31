// Instruction check for the fixed 74-byte live transpose block.
// R8 = rbp-0x29, RCX is a 4x4 float matrix. RBX = current manager.
// No state calls, no arithmetic, keep the original upload and bind sequence.
.intel_syntax noprefix
.text
.global transpose082
transpose082:
 movups xmm0,[rcx]
 movups xmm1,[rcx+16]
 movups xmm2,[rcx+32]
 movups xmm3,[rcx+48]
 vunpcklps xmm4,xmm0,xmm1
 vunpckhps xmm5,xmm0,xmm1
 vunpcklps xmm0,xmm2,xmm3
 vunpckhps xmm1,xmm2,xmm3
 vmovlhps xmm2,xmm4,xmm0
 vmovhlps xmm3,xmm0,xmm4
 vmovlhps xmm4,xmm5,xmm1
 vmovhlps xmm5,xmm1,xmm5
 movups [rbp-0x29],xmm2
 movups [rbp-0x19],xmm3
 movups [rbp-0x09],xmm4
 movups [rbp+0x07],xmm5
 lea rcx,[rbx+0x548]
 jmp short live_upload
 .org 74,0x90
 .org 0x1103f78-0x1103ed2,0x90
live_upload:
