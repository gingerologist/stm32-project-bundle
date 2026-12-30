2026-12-30

在开始ttf-beat的代码修改之前，发现ttf-compact的代码没有commit，而且ioc文件被修改过，应该是在设计ttf-beat的SCH/PCB时检查和修改过引脚。

在ttf-compact\Debug目录下的ttf-compact.elf文件的git hash-object结果为：

b22514425f309453021ecfe1d21495f65cba1883

与ttf-compact目录下的ttf-compact-v1.0-20261120.elf一致，前者的时间戳为2026/11/8 9:37，后者一样，应该是前者copy到后者的。因此无需单独备份前者。

在clean和build之后，得到的新elf文件hash值一致，这意味着源代码和二进制是一致的，仅仅是cube mx生成的源代码和ioc文件不一致。

因此在包含本文档更新的这个节点，ioc文件是被修改过的。需要重新生成代码和当前节点的代码diff，并参考旧原理图之后，还原ioc才能继续工作；或者忽略ioc并保持cubemx生成的代码不变，只修改其它逻辑部分。

----

在前一个commit 58de6cd71中，包含了ttf-compact v1.0的源码和dirty的ioc文件，tag为v1.0。

```bash
> git cat-file -p v1.0
object 58de6cd71ab5d0c885ce0bbea21649eb1e102ac9
type commit
tag v1.0
tagger matianfu <matianfu@gingerologist.com> 1798613530 +0800

ttf-compact release v1.0 (but ioc is dirty)
```

本文档不再修改。



