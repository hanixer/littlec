int main() {
    // Test less than (<)
    // Case 1: a < b is true
    int a1 = 0;
    int b1 = 1;
    if (a1 < b1) {
        a1 = 1;
    } else {
        a1 = 0;
    }
    // Case 2: a < b is false
    int a2 = 1;
    int b2 = 0;
    if (a2 < b2) {
        a2 = 10;
    } else {
        a2 = 20;
    }

    // Test greater than (>)
    // Case 1: a > b is false
    int a3 = 0;
    int b3 = 1;
    if (a3 > b3) {
        a3 = 100;
    } else {
        a3 = 200;
    }
    // Case 2: a > b is true
    int a4 = 1;
    int b4 = 0;
    if (a4 > b4) {
        a4 = 300;
    } else {
        a4 = 400;
    }

    // Test less than or equal (<=)
    // Case 1: a <= b is true (less than)
    int a5 = 0;
    int b5 = 1;
    if (a5 <= b5) {
        a5 = 1000;
    } else {
        a5 = 2000;
    }
    // Case 2: a <= b is true (equal)
    int a6 = 1;
    int b6 = 1;
    if (a6 <= b6) {
        a6 = 3000;
    } else {
        a6 = 4000;
    }
    // Case 3: a <= b is false
    int a7 = 2;
    int b7 = 1;
    if (a7 <= b7) {
        a7 = 5000;
    } else {
        a7 = 6000;
    }

    // Test greater than or equal (>=)
    // Case 1: a >= b is true (greater than)
    int a8 = 2;
    int b8 = 1;
    if (a8 >= b8) {
        a8 = 10000;
    } else {
        a8 = 20000;
    }
    // Case 2: a >= b is true (equal)
    int a9 = 1;
    int b9 = 1;
    if (a9 >= b9) {
        a9 = 30000;
    } else {
        a9 = 40000;
    }
    // Case 3: a >= b is false
    int a10 = 0;
    int b10 = 1;
    if (a10 >= b10) {
        a10 = 50000;
    } else {
        a10 = 60000;
    }

    return a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10;
}