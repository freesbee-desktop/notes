# Notas

O Notas é um aplicativo rápido de anotações locais em Markdown para o ambiente Freesbee.

## Escrevendo Notas

- As notas são salvas automaticamente em `~/.local/share/freesbee-notes/` como arquivos `.md` simples — não é necessário salvar manualmente.
- A primeira linha da nota vira o título na barra lateral; a segunda linha aparece como prévia.
- Fixe notas importantes (botão **Fixar** ou `Ctrl+Shift+P`) para mantê-las no topo da lista.
- Busque por títulos e conteúdo em tempo real com `Ctrl+F`.
- Uma nota deixada vazia é removida. **Mover para a Lixeira** envia a nota
  para a Lixeira, de onde o Arquivos pode restaurá-la.

## Markdown e Checklists

- Use `#` para títulos, `- ` para listas, `` ``` `` para blocos de código e `- [ ] ` para checklists (`Ctrl+Shift+L` insere um item de checklist na posição do cursor).
- Alterne para **Visualizar** (`Ctrl+P`) para ler o Markdown formatado e clicar direto nas caixas de seleção para concluir tarefas.

## Criação Rápida

Execute `freesbee-notes --new` (ou `freesbee-notes --new "Reunião"`) pelo terminal ou por um atalho global para abrir o app já criando uma nova nota.
Se o Notas já estiver aberto, a nova nota abre na mesma janela.

## Atalhos de Teclado

| Atalho | Ação |
| --- | --- |
| `Ctrl+N` | Nova nota |
| `Ctrl+F` | Buscar notas |
| `Ctrl+P` | Alternar Editar / Visualizar |
| `Ctrl+Shift+L` | Inserir item de checklist |
| `Ctrl+Shift+P` | Fixar ou desafixar nota |
| `Ctrl+E` | Exportar Markdown |
| `F1` | Abrir Ajuda |
| `Ctrl+Q` | Sair |
