int main() {
    int x = 7;
    {
        bool x = positive(x);
        print(x);
    }
    print(x);
    return 0;
}

bool positive(int value) {
    return value > 0;
}
