bool noisy() {
    print(99);
    return true;
}

int main() {
    int count;
    for (int i = 0; i < 6; i = i + 1) {
        if (i == 1) continue;
        if (i == 4) break;
        count = count + 1;
    }
    bool safe = true || noisy();
    if (count != 0 && 12 / count == 4) print(count);
    print(safe);
    return 0;
}
