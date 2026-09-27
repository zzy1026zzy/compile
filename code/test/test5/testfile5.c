int main() {
    printf("24371019\n");
    char str[15] = "helloworld";
    put_string(str);
    put_char('\n');
    get_string(str, 15);
    put_string(str);
    int a = -2;
    while (a < 10) {
        a++;
        if(a % 2 != 0)
            continue;
        put_int(a);
        put_char(' ');
    }
    return 0;
} 
