int plus(int a,int b){return a+b;}
char echo(char c){return c;}
void noop(){return;}
int main(){
 int x=plus(1,plus(2,3));
 char c=echo('a');
 char text[3]="hi";
 ; noop();
 if(x>0 && !x) x=x-1; else x=x+1;
 while(x>0){switch(x){case 1: x=x-1; continue; default: break;} break;}
 switch(c){case 'a': c=(char)x; break; default: break;}
 printf("%d%c%s",(int)c,c,text);
 return 0;
}
