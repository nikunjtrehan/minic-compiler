bool mark(int value) {
    print(value);
    return true;
}

int main() {
    bool a = false && mark(91);
    bool b = true || mark(92);
    if (a || (b && mark(3))) print(4);
    int i = 0;
    for (; i < 5; i = i + 1) {
        if (i == 1) continue;
        if (i == 3) break;
        print(i);
    }
    int unused = 0;
    unused = 10 / (i - 3);
    return 0;
}
