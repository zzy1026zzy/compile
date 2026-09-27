void f(int a){
    return;
}
int main() {
    printf("24371019\n");
    int a = 5;
    const int c[1] = {0};
    const char d[5] = "x";
    f(c[0]);
    if(!a){
        ;
    }

    if (a > 0 && a < 10) {
        printf("AND\n");
    }
    else if (a < 0 || a >= 100){
        printf("OR\n");
    }
    return 0;
} 
