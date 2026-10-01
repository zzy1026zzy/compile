char this_char(char m) {
    return m;
}
int first_second(int a[], int n) {
    int x = a[0] + a[1];
    return x;
}
int main() {
    printf("24371019\n");
    char m = get_char();
    char n = this_char(m);
    put_char(n);
    put_char('\n');
    int a[5] = {1,2,3,4,5};
    a[4] = 0;
    int sum = first_second(a, 5);
    put_int(sum);
    return 0;
} 
