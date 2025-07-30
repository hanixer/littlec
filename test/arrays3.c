int modify(int* elements) {
	elements[0] = 1;
	int i = elements[0];
	elements[i] = 2;
	elements[elements[i]] = elements[i] + 1;
	elements[3] = elements[2] + 1;
	return 2;
}

int sum(int* elements, int size) {
	int result = 0;
	for (int i = 0; i < size; i++) {
		result += elements[i];
	}
	return result;
}

int main() {
	int array[4];
	array[0] = 1;
	array[1] = 2;
	array[2] = 3;
	array[3] = 4;
	modify(array);
	int s = sum(array, 4);
	return s;
}
