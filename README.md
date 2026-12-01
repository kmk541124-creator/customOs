# 이게 뭐임

- 저의 홈서버의 os를 직접 만드는 것입니다 왜 잘 만들어 진거 있는데 이거 쓰냐면 C언어 안쓴지 오래되었기에 연습좀 할겸 어셈블리 찍먹 해볼겸 근데도 저만의 os는 만들고 싶고 해서 올림

# 어떻게 씀?
- 일단 저는 테스트를 qemu라는 가상 컴퓨터 구축 해주는걸로 했고요 

```
cd {폴더 경로위치}
i686-elf-as boot.s -o boot.o
i686-elf-as isr.s -o isr.o
i686-elf-gcc -c kernel.c -o kernel.o -std=gnu99 -ffreestanding -O2 -Wall -Wextra
i686-elf-gcc -T linker.ld -o myos.bin -ffreestanding -O2 -nostdlib boot.o isr.o kernel.o -lgcc
qemu-system-i386 -kernel myos.bin
isr.s: Assembler messages:
isr.s: Warning: end of file not at end of a line; newline inserted
```

저거 실행시키면 어셈블리로 구축해주고 qemu로 실행할 수 잇습니다
