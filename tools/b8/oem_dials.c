/* Decode the original PQ textures as RGBA for the ARM renderer. */
#include <stdio.h>
#include <png.h>
#include <stdlib.h>
int main(int argc,char **argv){
 const char *names[]={"pqDial","pqHand","pqBlack","pqRed","pqForce"};
 if(argc!=3&&argc!=6)return 1;
 for(int i=1;i<argc;i++){
  png_image p={.version=PNG_IMAGE_VERSION};
  if(!png_image_begin_read_from_file(&p,argv[i]))return 2;
  if(p.width!=(i==1?231:254)||p.height!=p.width)return 3;
  p.format=PNG_FORMAT_RGBA;
  unsigned char *a=malloc(PNG_IMAGE_SIZE(p));
  if(!a||!png_image_finish_read(&p,NULL,a,0,NULL))return 4;
  if(i==2)for(unsigned j=0;j<p.width*p.height;j++){
   unsigned x=j%p.width,y=j/p.width;
   if(a[4*j+3]&&(x<118||x>=136||y<35||y>=80))return 5;
  }
  printf("static const unsigned char %s[]={\n",names[i-1]);
  for(size_t n=0;n<PNG_IMAGE_SIZE(p);n++)printf("%u,%s",a[n],n%32==31?"\n":"");
  puts("};");free(a);png_image_free(&p);
 }
 return 0;
}
