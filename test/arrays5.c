int sum(int* elements, int size) {
	int result = 0;
	for (int i = 0; i < size; i++) {
		result += elements[i];
	}
	return result;
}

int test1() {
	int array[3] = {2, 3, 4};
	return sum(array, 3);
}

int test2() {
	int array[] = {2, 3, 4};
	return sum(array, 3);
}

int test3() {
	int array[4] = {2, 3, 4};
	return sum(array, 4);
}

int main() {
	int a = test1();
	int b = test2();
	int c = test3();
	return a + b * 10 + c * 100;
}

