int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

int main() {
    for (int i = 0; i < 6; i = i + 1) {
        if (i == 0) continue;
        print(factorial(i));
    }
    return 0;
}
