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
	int s = sum(array, 4);
	return s;
}
