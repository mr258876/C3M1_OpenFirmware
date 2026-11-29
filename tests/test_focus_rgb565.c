/* Copyright (C) 2026 mr258876
 * SPDX-License-Identifier: AGPL-3.0-only
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "c3_preview_dma_render.h"
static uint16_t img[240][320];
static uint32_t rng=0x12345678u;
static unsigned rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static unsigned component(uint16_t p,unsigned c){return c==0?p>>11:c==1?(p>>5)&63u:p&31u;}
static unsigned dist(uint16_t a,uint16_t b){
    unsigned best=0;
    for(unsigned i=0;i<3;i++){
        unsigned d=(unsigned)__builtin_abs((int)component(a,i)-(int)component(b,i));
        if(i!=1)d=(63u*d+15u)/31u;
        if(d>best)best=d;
    }
    return best;
}
static unsigned edge(unsigned x,unsigned y){return dist(img[y][x],img[y][x-1])+dist(img[y][x],img[y-1][x]);}
static unsigned visible(uint16_t p){return (p&0xf79eu)!=0u;}
static uint32_t pack(uint16_t c){uint8_t p[]={c>>8,c};return c3_color_pack(p);}
int main(void){
    for(unsigned p=0;p<65536;p++){
        assert(pack(p)==((p>>11)<<13|((p>>5)&63u)<<6|(p&31u)));
        assert(c3_color_visible(pack(p))==visible(p));
    }
    unsigned n=0;
    for(int r=-31;r<=31;r++)for(int g=-63;g<=63;g++)for(int b=-31;b<=31;b++){
        uint16_t a=(r>0?r:0)*2048+(g>0?g:0)*32+(b>0?b:0);
        uint16_t z=(r<0?-r:0)*2048+(g<0?-g:0)*32+(b<0?-b:0);
        assert(c3_color_edge(pack(a),pack(z),pack(a))==dist(a,z));n++;
    }
    assert(n==504063u);assert(C3_SCORE_SP_COUNT==15264u);
    for(unsigned mean=0;mean<=126;mean++){
        c3_focus_t f;c3_focus_reset(&f);f.roi_sum=mean*4800u;c3_focus_end_frame_area(&f,4800u);
        unsigned t=16u+mean*2u;if(t<22)t=22;if(t>55)t=55;assert(f.threshold==t);
        c3_settings_t s;c3_settings_defaults(&s);
        for(unsigned mode=0;mode<3;mode++){s.sensitivity=mode;assert(c3_settings_peak_threshold(&s,t)==(unsigned)((int)t+8-8*(int)mode));}
    }
    for(unsigned kind=0;kind<6;kind++)for(unsigned cfg=0;cfg<8;cfg++){
        for(unsigned y=0;y<240;y++)for(unsigned x=0;x<320;x++){
            uint16_t v=rnd();
            if(kind==0)v=0;
            if(kind==1)v=(x^y)&1?0xffff:0;
            if(kind==2)v=(x&3u)==2u&&(y&3u)==2u?0xf800:0x019f;
            if(kind==3)v=((x&3u)==2u&&(y&3u)==2u?19u:16u)<<5;
            if(kind==4)v=(x/9+y/11)&1?0x7bef:0x39e7;
            img[y][x]=v;
        }
        c3_focus_t f,solo_f;c3_focus_reset(&f);c3_focus_reset(&solo_f);
        c3_score_t s,solo;c3_score_reset(&s);c3_score_reset(&solo);
        c3_peak_exp_t exp={0},solo_exp={0};
        c3_peak_exp_begin(&exp,C3_PEAK_AREA_FULL_SPARSE,1);
        c3_score_schedule_frame(&s,C3_SCORE_FULL_SPARSE,1);
        c3_score_schedule_frame(&solo,C3_SCORE_FULL_SPARSE,0);
        c3_live_render_t p={.grid=cfg&1u,.mono=(cfg>>1)&1u,.peaking=1,.score_sample=1,.score_shared=1,.score_mode=C3_SCORE_FULL_SPARSE,.peak_area=C3_PEAK_AREA_FULL_SPARSE,.threshold=14,.color=0xf800};
        c3_live_render_t q=p;q.peaking=0;q.score_shared=0;
        unsigned sum=0,roi=0,count=0;
        for(unsigned y=0;y<240;y++){
            uint8_t row[640],other[640],expect[640],bits[40];
            for(unsigned x=0;x<320;x++){c3_effect_put565(row,x,img[y][x]);}
            memcpy(other,row,640);memcpy(expect,row,640);
            for(unsigned i=0;i<40;i++)bits[i]=(uint8_t)rnd();
            const uint8_t *mask=(cfg&4u)&&(y<24||y>=216)?bits:NULL;
            for(unsigned x=0;x<320;x++){
                uint16_t v=img[y][x];if(p.mono)v=c3_effect_gray565(v);
                if(x>=2&&y>=24&&y<216){
                    unsigned ax=x&~1u,ay=y&~1u;
                    unsigned e=edge(ax,ay);
                    if(x==ax&&y==ay){sum+=e;count++;if(x>=80&&x<240&&y>=60&&y<180)roi+=e;}
                    if(visible(img[ay][ax])&&e>=p.threshold)v=p.color;
                }
                c3_effect_put565(expect,x,v);
            }
            c3_peak_fast_overlay(expect,y,p.grid,mask);
            c3_live_render_row(row,y,mask,&p,&f,&s,&exp);
            c3_live_render_row(other,y,mask,&q,&solo_f,&solo,&solo_exp);
            assert(!memcmp(row,expect,640));
        }
        assert(count==15264&&s.count==count&&solo.count==count);
        assert(s.sum==sum&&solo.sum==sum&&f.roi_sum==roi);
        c3_score_end_frame(&s);c3_score_end_frame(&solo);assert(s.score==solo.score);
    }
    puts("PASS production RGB565: all pixel codes, 504063 signed differences, 127 adaptive means x 3 sensitivities, 48 frames, exact score and overlay parity");
    return 0;
}
