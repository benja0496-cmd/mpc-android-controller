/* l'ecran de la MPC a distance n'est pas dans cette version */
#define pthread_mutex_lock(m)
#define pthread_mutex_unlock(m)
#define RSX 32
#define RSMX 1
static int wifi_on,dehors,rs_dispo,rs_pos=5,rs_tient,rs_on,rs_ok,rs_neuf,rs_ev=-1,rs_x0,rs_y0,rs_aw,rs_ah,rs_w,rs_h,rs_iw,rs_ih;
static char rs_ip[24],rs_mdp[24],rs_msg[2][80];static uint32_t rs_img[1][1];static void rs_cadre(void);
static void rs_reveil(int f){(void)f;}
static void rs_dire(const char*a,const char*b){(void)a;(void)b;}
static void rs_toucher(int k,int id,int X,int Y){(void)k;(void)id;(void)X;(void)Y;}
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#include "../c/stb_image.h"
