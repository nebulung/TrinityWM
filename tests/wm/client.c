// SPDX-License-Identifier: GPL-2.0-or-later
// Scripted test client: commands on stdin, events on stdout.
#define _GNU_SOURCE
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <signal.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>
#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-client-protocol.h"
#include "keyboard-shortcuts-inhibit-client-protocol.h"
#include "primary-selection-client-protocol.h"
static struct wl_display *dpy; static struct wl_compositor *comp; static struct wl_shm *shm;
static struct xdg_wm_base *wm; static struct wl_seat *seat; static struct zxdg_decoration_manager_v1 *deco; static struct zwp_primary_selection_device_manager_v1 *psm; static struct zwp_keyboard_shortcuts_inhibit_manager_v1 *inhib;
struct win { struct wl_surface *s; struct xdg_surface *x; struct xdg_toplevel *t; struct xdg_popup *p; int w,h; bool want; const char *name; };
static struct win top={.w=300,.h=200,.name="top"}, pop={.w=200,.h=150,.name="popup"};
#define LOG(...) (printf(__VA_ARGS__), fflush(stdout))
static struct wl_buffer *buf(int w,int h,uint32_t c){ int fd=memfd_create("b",0); size_t n=(size_t)w*h*4; if(ftruncate(fd,n))exit(2);
 uint32_t*d=mmap(0,n,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0); for(size_t i=0;i<n/4;i++)d[i]=c; munmap(d,n);
 struct wl_shm_pool*p=wl_shm_create_pool(shm,fd,n); struct wl_buffer*b=wl_shm_pool_create_buffer(p,0,w,h,w*4,WL_SHM_FORMAT_XRGB8888); wl_shm_pool_destroy(p); close(fd); return b; }
static void xconf(void*d,struct xdg_surface*x,uint32_t ser){ struct win*w=d; xdg_surface_ack_configure(x,ser); LOG("%s configure %dx%d\n",w->name,w->w,w->h);
 if(w->want){ wl_surface_attach(w->s,buf(w->w,w->h,w==&top?0xff3366aa:0xffaa6633),0,0); wl_surface_damage(w->s,0,0,9999,9999);} wl_surface_commit(w->s);} 
static const struct xdg_surface_listener xl={xconf};
static void tconf(void*d,struct xdg_toplevel*t,int w,int h,struct wl_array*st){ if(w>0)top.w=w; if(h>0)top.h=h; uint32_t*s; char o[99]=""; wl_array_for_each(s,st)sprintf(o+strlen(o)," %u",*s); LOG("top states%s\n",o);} 
static void tclose(void*d,struct xdg_toplevel*t){exit(0);} static void tb(void*d,struct xdg_toplevel*t,int w,int h){} static void tc(void*d,struct xdg_toplevel*t,struct wl_array*a){}
static const struct xdg_toplevel_listener tl={tconf,tclose,tb,tc};
static void pconf(void*d,struct xdg_popup*p,int x,int y,int w,int h){pop.w=w;pop.h=h;LOG("popup at %d,%d %dx%d\n",x,y,w,h);} static void pdone(void*d,struct xdg_popup*p){LOG("popup done\n");xdg_popup_destroy(pop.p);xdg_surface_destroy(pop.x);wl_surface_destroy(pop.s);} static void prep(void*d,struct xdg_popup*p,uint32_t t){LOG("popup repositioned %u\n",t);} 
static const struct xdg_popup_listener pl={pconf,pdone,prep};
// Drag and drop. The text offered is the client's title.
static struct wl_data_device_manager *ddm; static struct wl_data_device *dd; static struct wl_data_offer *dnd; static uint32_t press_serial; static const char *me="tc";
static void readback(const char*what,int fd){fflush(stdout);if(fork()==0){char b[200];size_t n=0;ssize_t k;while(n<sizeof(b)-1&&(k=read(fd,b+n,sizeof(b)-1-n))>0)n+=k;b[n]=0;LOG("%s got \"%s\"\n",what,b);_exit(0);}close(fd);}
static void st(void*d,struct wl_data_source*s,const char*m){} static void ssend(void*d,struct wl_data_source*s,const char*m,int fd){if(write(fd,me,strlen(me))<0)LOG("write failed\n");close(fd);} static void scan(void*d,struct wl_data_source*s){LOG("drag cancelled\n");wl_data_source_destroy(s);} 
static void sdrop(void*d,struct wl_data_source*s){LOG("drag dropped\n");} static void sfin(void*d,struct wl_data_source*s){LOG("drag finished\n");wl_data_source_destroy(s);} static void sact(void*d,struct wl_data_source*s,uint32_t a){}
static const struct wl_data_source_listener dsl={st,ssend,scan,sdrop,sfin,sact};
static void doff(void*d,struct wl_data_device*x,struct wl_data_offer*o){} 
static void dent(void*d,struct wl_data_device*x,uint32_t ser,struct wl_surface*f,wl_fixed_t a,wl_fixed_t b,struct wl_data_offer*o){LOG("dnd enter %.0f,%.0f\n",wl_fixed_to_double(a),wl_fixed_to_double(b));dnd=o;if(o){wl_data_offer_accept(o,ser,"text/plain");wl_data_offer_set_actions(o,1,1);}}
static void dlea(void*d,struct wl_data_device*x){LOG("dnd leave\n");dnd=0;} static void dmot(void*d,struct wl_data_device*x,uint32_t t,wl_fixed_t a,wl_fixed_t b){LOG("dnd motion %.0f,%.0f\n",wl_fixed_to_double(a),wl_fixed_to_double(b));}
static void ddro(void*d,struct wl_data_device*x){int p[2];LOG("dnd drop\n");if(!dnd||pipe(p))return;wl_data_offer_receive(dnd,"text/plain",p[1]);wl_display_flush(dpy);close(p[1]);readback("dnd",p[0]);wl_data_offer_finish(dnd);wl_data_offer_destroy(dnd);dnd=0;}
static void dsel(void*d,struct wl_data_device*x,struct wl_data_offer*o){} static const struct wl_data_device_listener ddl={doff,dent,dlea,dmot,ddro,dsel};
static void drag(uint32_t serial){struct wl_data_source*q=wl_data_device_manager_create_data_source(ddm);wl_data_source_add_listener(q,&dsl,0);wl_data_source_offer(q,"text/plain");wl_data_source_set_actions(q,1);
 struct wl_surface*i=wl_compositor_create_surface(comp);wl_data_device_start_drag(dd,q,top.s,i,serial);wl_surface_attach(i,buf(40,40,0xff33cc33),0,0);wl_surface_damage(i,0,0,99,99);wl_surface_commit(i);} 
// Primary selection: "select" offers the title, a middle click pastes.
static struct zwp_primary_selection_device_v1 *psd; static struct zwp_primary_selection_offer_v1 *prim;
static void pssend(void*d,struct zwp_primary_selection_source_v1*s,const char*m,int fd){if(write(fd,me,strlen(me))<0)LOG("write failed\n");close(fd);} static void pscan(void*d,struct zwp_primary_selection_source_v1*s){LOG("selection replaced\n");zwp_primary_selection_source_v1_destroy(s);}
static const struct zwp_primary_selection_source_v1_listener psl={pssend,pscan};
static void pdoff(void*d,struct zwp_primary_selection_device_v1*x,struct zwp_primary_selection_offer_v1*o){} static void pdsel(void*d,struct zwp_primary_selection_device_v1*x,struct zwp_primary_selection_offer_v1*o){LOG("primary %s\n",o?"offered":"empty");prim=o;}
static const struct zwp_primary_selection_device_v1_listener pdl={pdoff,pdsel};
static void paste(void){int p[2];if(!prim||pipe(p)){LOG("nothing to paste\n");return;}zwp_primary_selection_offer_v1_receive(prim,"text/plain",p[1]);wl_display_flush(dpy);close(p[1]);readback("paste",p[0]);}
static void ping(void*d,struct xdg_wm_base*b,uint32_t s){xdg_wm_base_pong(b,s);} static const struct xdg_wm_base_listener wl={ping};
static void pe(void*d,struct wl_pointer*p,uint32_t s,struct wl_surface*f,wl_fixed_t x,wl_fixed_t y){LOG("ptr enter %.0f,%.0f\n",wl_fixed_to_double(x),wl_fixed_to_double(y));}
static void ple(void*d,struct wl_pointer*p,uint32_t s,struct wl_surface*f){LOG("ptr leave\n");}
static void pm(void*d,struct wl_pointer*p,uint32_t t,wl_fixed_t x,wl_fixed_t y){LOG("ptr motion %.0f,%.0f\n",wl_fixed_to_double(x),wl_fixed_to_double(y));}
static void pb(void*d,struct wl_pointer*p,uint32_t s,uint32_t t,uint32_t b,uint32_t st){if(st)press_serial=s;LOG("ptr button %u %u\n",b,st);if(b==274&&st)paste();}
static void pa(void*d,struct wl_pointer*p,uint32_t t,uint32_t a,wl_fixed_t v){} static void pf(void*d,struct wl_pointer*p){} static void pas(void*d,struct wl_pointer*p,uint32_t a){} static void past(void*d,struct wl_pointer*p,uint32_t t,uint32_t a){} static void pad(void*d,struct wl_pointer*p,uint32_t a,int32_t v){}
static const struct wl_pointer_listener ptl={pe,ple,pm,pb,pa,pf,pas,past,pad};
static struct xkb_context*xc; static struct xkb_keymap*xm; static struct xkb_state*xs;
static void km(void*d,struct wl_keyboard*k,uint32_t f,int fd,uint32_t s){char*m=mmap(0,s,PROT_READ,MAP_PRIVATE,fd,0);close(fd);if(!xc)xc=xkb_context_new(0);xkb_state_unref(xs);xkb_keymap_unref(xm);xm=xkb_keymap_new_from_string(xc,m,XKB_KEYMAP_FORMAT_TEXT_V1,0);xs=xkb_state_new(xm);munmap(m,s);LOG("keymap");for(xkb_layout_index_t i=0;i<xkb_keymap_num_layouts(xm);i++)LOG(" [%s]",xkb_keymap_layout_get_name(xm,i));LOG("\n");} static void ke(void*d,struct wl_keyboard*k,uint32_t s,struct wl_surface*f,struct wl_array*a){LOG("kbd enter\n");} static void kl(void*d,struct wl_keyboard*k,uint32_t s,struct wl_surface*f){LOG("kbd leave\n");}
static void kk(void*d,struct wl_keyboard*k,uint32_t s,uint32_t t,uint32_t c,uint32_t st){char n[64]="";if(xs)xkb_keysym_get_name(xkb_state_key_get_one_sym(xs,c+8),n,sizeof(n));LOG("key %u %u %s\n",c,st,n);} static void kmod(void*d,struct wl_keyboard*k,uint32_t s,uint32_t a,uint32_t b,uint32_t c,uint32_t g){if(xs)xkb_state_update_mask(xs,a,b,c,0,0,g);} static void kr(void*d,struct wl_keyboard*k,int32_t r,int32_t dl){LOG("repeat %d a second after %d ms\n",r,dl);}
static const struct wl_keyboard_listener kbl={km,ke,kl,kk,kmod,kr};
static void caps(void*d,struct wl_seat*s,uint32_t c){static bool P,K; if((c&1)&&!P){P=1;wl_pointer_add_listener(wl_seat_get_pointer(s),&ptl,0);} if((c&2)&&!K){K=1;wl_keyboard_add_listener(wl_seat_get_keyboard(s),&kbl,0);}}
static void sn(void*d,struct wl_seat*s,const char*n){} static const struct wl_seat_listener sl={caps,sn};
static void glob(void*d,struct wl_registry*r,uint32_t n,const char*i,uint32_t v){
#define B(I,ptr,ver) if(!strcmp(i,I.name)) ptr=wl_registry_bind(r,n,&I,v<ver?v:ver)
 B(wl_compositor_interface,comp,4); B(wl_shm_interface,shm,1); B(wl_seat_interface,seat,5); B(xdg_wm_base_interface,wm,3); B(zwp_primary_selection_device_manager_v1_interface,psm,1); B(wl_data_device_manager_interface,ddm,3); B(zxdg_decoration_manager_v1_interface,deco,1); B(zwp_keyboard_shortcuts_inhibit_manager_v1_interface,inhib,1);} 
static void gone(void*d,struct wl_registry*r,uint32_t n){} static const struct wl_registry_listener rl={glob,gone};
static struct xdg_positioner*positioner(int x,int y){struct xdg_positioner*q=xdg_wm_base_create_positioner(wm);xdg_positioner_set_size(q,200,150);xdg_positioner_set_anchor_rect(q,x,y,1,1);xdg_positioner_set_anchor(q,XDG_POSITIONER_ANCHOR_BOTTOM_RIGHT);xdg_positioner_set_gravity(q,XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);xdg_positioner_set_constraint_adjustment(q,1|2|4|8);return q;}
static void cmd(char*l){int a=0,b=0;char c[32]="";sscanf(l,"%31s %d %d",c,&a,&b);
 if(!strcmp(c,"map")){top.want=1;xdg_toplevel_set_title(top.t,me);xdg_toplevel_set_app_id(top.t,me);/* unmapping forgets them */wl_surface_attach(top.s,0,0,0);wl_surface_commit(top.s);} 
 else if(!strcmp(c,"draw")){top.want=1;wl_surface_attach(top.s,buf(top.w,top.h,0xff3366aa),0,0);wl_surface_damage(top.s,0,0,9999,9999);wl_surface_commit(top.s);}
 else if(!strcmp(c,"unmap")){top.want=0;wl_surface_attach(top.s,0,0,0);wl_surface_commit(top.s);} 
 else if(!strcmp(c,"min"))xdg_toplevel_set_minimized(top.t); else if(!strcmp(c,"max"))xdg_toplevel_set_maximized(top.t); else if(!strcmp(c,"full"))xdg_toplevel_set_fullscreen(top.t,0);
 else if(!strcmp(c,"popup")){pop.want=1;pop.s=wl_compositor_create_surface(comp);pop.x=xdg_wm_base_get_xdg_surface(wm,pop.s);xdg_surface_add_listener(pop.x,&xl,&pop);struct xdg_positioner*q=positioner(a,b);pop.p=xdg_surface_get_popup(pop.x,top.x,q);xdg_popup_add_listener(pop.p,&pl,0);wl_surface_commit(pop.s);} 
 else if(!strcmp(c,"menu")){pop.want=1;pop.s=wl_compositor_create_surface(comp);pop.x=xdg_wm_base_get_xdg_surface(wm,pop.s);xdg_surface_add_listener(pop.x,&xl,&pop);pop.p=xdg_surface_get_popup(pop.x,top.x,positioner(a,b));xdg_popup_add_listener(pop.p,&pl,0);xdg_popup_grab(pop.p,seat,press_serial);wl_surface_commit(pop.s);}
 else if(!strcmp(c,"unmenu"))pdone(0,pop.p);
 else if(!strcmp(c,"geo")){xdg_surface_set_window_geometry(top.x,a,b,top.w-2*a,top.h-2*b);wl_surface_commit(top.s);}
 else if(!strcmp(c,"sub")){static struct win sub={.w=200,.h=150,.want=1,.name="sub"};sub.s=wl_compositor_create_surface(comp);sub.x=xdg_wm_base_get_xdg_surface(wm,sub.s);xdg_surface_add_listener(sub.x,&xl,&sub);sub.p=xdg_surface_get_popup(sub.x,pop.x,positioner(a,b));xdg_popup_add_listener(sub.p,&pl,0);wl_surface_commit(sub.s);}
 else if(!strcmp(c,"repos")){xdg_popup_reposition(pop.p,positioner(a,b),7);} 
 else if(!strcmp(c,"inhibit")){zwp_keyboard_shortcuts_inhibit_manager_v1_inhibit_shortcuts(inhib,top.s,seat);}
 else if(!strcmp(c,"drag"))drag(press_serial); else if(!strcmp(c,"baddrag"))drag(1);
 else if(!strcmp(c,"select")||!strcmp(c,"badselect")){if(!psm)LOG("no primary selection\n");else{struct zwp_primary_selection_source_v1*q=zwp_primary_selection_device_manager_v1_create_source(psm);zwp_primary_selection_source_v1_add_listener(q,&psl,0);zwp_primary_selection_source_v1_offer(q,"text/plain");zwp_primary_selection_device_v1_set_selection(psd,q,c[0]=='b'?1:press_serial);}}
 else if(!strcmp(c,"sync")){wl_display_roundtrip(dpy);LOG("synced\n");return;}
 else if(!strcmp(c,"quit"))exit(0); LOG("did %s\n",c);} 
int main(int argc,char**argv){dpy=wl_display_connect(0);if(!dpy)return 3;struct wl_registry*r=wl_display_get_registry(dpy);wl_registry_add_listener(r,&rl,0);wl_display_roundtrip(dpy);
 xdg_wm_base_add_listener(wm,&wl,0);if(seat)wl_seat_add_listener(seat,&sl,0);if(argc>1)me=argv[1];if(ddm&&seat){dd=wl_data_device_manager_get_data_device(ddm,seat);wl_data_device_add_listener(dd,&ddl,0);}if(psm&&seat){psd=zwp_primary_selection_device_manager_v1_get_device(psm,seat);zwp_primary_selection_device_v1_add_listener(psd,&pdl,0);}signal(SIGCHLD,SIG_IGN);
 top.s=wl_compositor_create_surface(comp);top.x=xdg_wm_base_get_xdg_surface(wm,top.s);xdg_surface_add_listener(top.x,&xl,&top);top.t=xdg_surface_get_toplevel(top.x);xdg_toplevel_add_listener(top.t,&tl,0);
 xdg_toplevel_set_title(top.t,argc>1?argv[1]:"tc");xdg_toplevel_set_app_id(top.t,argc>1?argv[1]:"tc");
 if(deco)zxdg_toplevel_decoration_v1_set_mode(zxdg_decoration_manager_v1_get_toplevel_decoration(deco,top.t),2);
 struct pollfd f[2]={{wl_display_get_fd(dpy),POLLIN},{0,POLLIN}};char line[200];size_t n=0;
 for(;;){wl_display_dispatch_pending(dpy);wl_display_flush(dpy);poll(f,2,-1);
  if(f[0].revents){if(wl_display_dispatch(dpy)<0){LOG("disconnected %d\n",wl_display_get_error(dpy));return 4;}}
  if(f[1].revents){char ch;if(read(0,&ch,1)<=0)return 0;if(ch=='\n'){line[n]=0;n=0;cmd(line);}else if(n<199)line[n++]=ch;}}}
