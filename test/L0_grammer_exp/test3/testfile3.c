void get_print() {
    char a = get_char();
    put_char(a);
    put_char('\n');
    return;
}
int main() {
    printf("24371019\n");
    int x;
    x = get_int();
    get_print();
    if(x <= 0) {
        printf("invalid");
        return 0;
    }
    switch (x)
    {
    case 1:
        printf("1");
        break;
    case 2:
        printf("2");
        break;
    default:
        printf("%d", (10/2)%2);
        break;
    }
    return 0;
} 
