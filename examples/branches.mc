int choose(bool high, int n) {
    int result = n;
    if (high) result = n + 0;
    else result = n * 2;
    return result;
}

int main() {
    print(choose(true, 5));
    return choose(false, 7);
}
