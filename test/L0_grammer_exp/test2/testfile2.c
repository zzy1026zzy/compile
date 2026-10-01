int add3(int a, int b, int c) {
    int r;
    r = a + b + c;
    return r;
}
int main() {
    printf("24371019\n");
    static int a, b, c;
    a = get_int();
    b = get_int();
    c = get_int();
    int d;
    d = add3(a, b, c);
    int e = (int)+-+ d;
    printf("%d", e);
    return 0;
} 
