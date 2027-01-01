def checksum(n):
    state = 17
    for i in range(n):
        state = (state * 48271 + i) % 2147483647
    return state


if __name__ == "__main__":
    print(checksum(int(input())))
