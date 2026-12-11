# NEX-Godot — protótipo inicial para Termux (ARM64)

Este pacote incorpora o interpretador C11 da NEX 0.2 e cria uma GDExtension C++ que registra o nó nativo `NEXRunner`.

## Estado real deste pacote

**Isto ainda NÃO substitui o GDScript e ainda NÃO registra `.nex` como linguagem nativa do editor.** É a primeira integração executável: o Godot carrega a extensão e o nó `NEXRunner` pode executar texto NEX usando o interpretador original. A integração completa exige implementar `ScriptLanguageExtension`, `ScriptExtension`, instâncias de script, introspecção de propriedades/métodos e a ponte de objetos/Variant do Godot. Isso será uma etapa posterior; não seria correto declarar essa parte pronta.

O runtime preserva o parser/interpretador do arquivo `NEX_0.2/nex.c`, mas transforma o `main()` em `nex_execute_source()` para que a engine possa chamá-lo.

## Requisitos

- Termux ARM64
- clang, git, python, scons e make instalados
- Godot 4.6 para Android (a extensão precisa corresponder à versão/ABI da engine)
- Espaço para compilar o `godot-cpp`

Instale apenas o que faltar:

```sh
pkg install git python scons clang make
```

## 1. Extrair o projeto

Se o ZIP estiver em Downloads:

```sh
cd ~
mkdir -p projetos
cd projetos
unzip ~/storage/downloads/NEX-Godot-Termux.zip
cd NEX-Godot-Termux
```

Se o nome/caminho do ZIP for diferente, ajuste somente a linha do `unzip`.

## 2. Baixar godot-cpp 4.6

```sh
git submodule update --init --recursive
```

Se o checkout da branch 4.6 não existir no remoto, use o comando abaixo e confira a branch compatível com a versão exata do Godot:

```sh
git -C godot-cpp fetch --all --tags
git -C godot-cpp checkout 4.6
```

## 3. Compilar para Android ARM64 no Termux

O build de GDExtension para Android depende do toolchain e do ABI usados pela sua instalação do Godot. Primeiro tente:

```sh
scons platform=android target=template_debug arch=arm64
```

O `godot-cpp` pode exigir opções adicionais dependendo do commit e do ambiente. Se o SCons reclamar de `ANDROID_NDK_ROOT`/`ANDROID_NDK_HOME`, isso significa que o build está tentando usar o toolchain Android; o Clang do Termux sozinho não substitui o NDK usado para gerar bibliotecas Android distribuíveis.

**Importante:** uma `.so` compilada diretamente para o ambiente Termux não deve ser presumida compatível com o Godot Android. A biblioteca final precisa ser construída para o ABI Android aceito pelo Godot e empacotada no projeto/exportação Android.

## 4. Teste do runtime C isolado

O projeto mantém o código original em `nex/nex.c`. Para testar o interpretador de forma independente, compile uma cópia com um pequeno `main` de teste ou use a versão original `nex` que veio no ZIP 0.2.

## 5. Uso do nó

Depois que a extensão estiver compilada e carregável pelo Godot:

1. Copie `nex.gdextension` e `bin/libnex_godot.so` para a raiz de um projeto Godot.
2. Ative/carregue a extensão no projeto.
3. Adicione um nó `NEXRunner`.
4. Preencha `source_code` com código NEX.
5. Ative `execute_on_ready` para executar no `_ready`.

Exemplo:

```nex
print<"NEX rodando no Godot"> 
val total : 20 + 22
print<total>
```

Também é possível chamar `execute_text("...")` no nó a partir de ferramentas do editor para testar trechos.

## Limitações conhecidas do NEX 0.2

- O runtime atual usa `printf`/`stderr`; saída pode aparecer no log nativo, não como `print()` do Godot.
- O interpretador não tem acesso a `Node`, `Input`, `Vector2`, `SceneTree`, sinais ou propriedades do Godot.
- `extends`, callbacks `_ready`/`_process`, `@export` e `signal` ainda não fazem parte do parser original.
- O runtime original tem alocações sem uma rotina completa de liberação; sessões longas de execução repetida precisam de gerenciamento de memória antes de uso em jogo.
- O `NEXRunner` é um nó de teste, não um script anexável `.nex` equivalente ao GDScript.

## Próximas etapas técnicas

1. Trocar `printf` por callbacks de saída/erro encaminhados ao Godot.
2. Criar uma representação de valores NEX capaz de armazenar `Variant` e `Object*` do Godot.
3. Implementar acesso a propriedades e chamadas de métodos em objetos Godot.
4. Definir AST/bytecode e ciclo de vida de instâncias de script.
5. Implementar `ScriptLanguageExtension` + `ScriptExtension` e registro do tipo `.nex` no editor.
6. Adicionar análise estática, autocomplete, erros por linha e depurador.

Consulte a documentação oficial de `ScriptLanguageExtension` e `ScriptExtension` da mesma versão da engine antes de avançar a camada de linguagem.

## Projeto de demonstração

A pasta `demo/` é um projeto Godot separado. Copie a biblioteca compilada para `demo/bin/libnex_godot.so` (e confirme que o `.gdextension` está na raiz `demo/`). Abra `demo/project.godot` no Godot. A cena `main.tscn` contém um `NEXRunner` de exemplo.
