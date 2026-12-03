# 이게 뭐임

- 저의 홈서버의 os를 직접 만드는 것입니다 왜 잘 만들어 진거 있는데 이거 쓰냐면 C언어 안쓴지 오래되었기에 연습좀 할겸 어셈블리 찍먹 해볼겸 근데도 저만의 os는 만들고 싶고 해서 올림

# 어떻게 씀?
- 일단 저는 테스트를 qemu라는 가상 컴퓨터 구축 해주는걸로 테스트 했고요 12월 3일 기준으로 완성은 했지만 학교라서 직접 서버에는 못돌려봤음 

```
cd {폴더 경로 위치}
i686-elf-as boot.s -o boot.o
i686-elf-as isr.s -o isr.o
i686-elf-gcc -c kernel.c -o kernel.o -std=gnu99 -ffreestanding -O2 -Wall -Wextra
i686-elf-gcc -T linker.ld -o myos.bin -ffreestanding -O2 -nostdlib boot.o isr.o kernel.o -lgcc //빌드
```

저거 실행시키면 어셈빌리 빌드되서 .o파일로 새롭게 하나 생성 됩니다 

# 12월 3일 수정
실행 코드가 살짝 바뀌었습니다 
```
qemu-system-i386 -kernel myos.bin -nic user,hostfwd=udp::5555-:7
```