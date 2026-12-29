import SwiftUI
import StudioCore

struct Page<Content: View>: View {
    @ViewBuilder let content: Content
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 28) { content }
                .frame(maxWidth: 860, alignment: .leading).padding(28).frame(maxWidth: .infinity)
        }
    }
}

struct Block<Content: View>: View {
    let title: String
    @ViewBuilder let content: Content
    var body: some View {
        VStack(alignment: .leading, spacing: 12) { Text(title).font(.title3.weight(.semibold)); content }
    }
}

struct FactRow: View {
    let name: String, value: String
    var body: some View {
        HStack(alignment: .firstTextBaseline) {
            Text(name).foregroundStyle(.secondary).frame(width: 190, alignment: .leading)
            Text(value).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
        }
    }
}

struct OverviewView: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        let unit = model.project.unit
        Page {
            Block(title: "\(unit.partNumber), instalada no \(unit.installedIn)") {
                FactRow(name: "Origem", value: unit.origin)
                FactRow(name: "Hardware e firmware", value: "\(unit.hardware) / \(unit.firmware)")
                FactRow(name: "Bluetooth", value: unit.bluetooth)
                FactRow(name: "CarPlay e Android Auto", value: "\(unit.carPlay) / \(unit.androidAuto)")
                HStack {
                    Text("PACK_TYPE lido na central").foregroundStyle(.secondary).frame(width: 190, alignment: .leading)
                    Picker("", selection: Binding(get: { unit.packType ?? "" }, set: { v in model.edit { $0.unit.packType = v.isEmpty ? nil : v } })) {
                        Text("Ainda não lido").tag("")
                        Text("VW_PQ_PSS (100 kbps)").tag("VW_PQ_PSS")
                        Text("VW_PQ_PSS_HS (500 kbps)").tag("VW_PQ_PSS_HS")
                    }.labelsHidden().frame(width: 240)
                }
            }
            Block(title: "Projeto") {
                TextField("Nome do projeto", text: Binding(get: { model.project.name }, set: { v in model.edit("name") { $0.name = v } }))
                    .textFieldStyle(.roundedBorder).frame(maxWidth: 320)
                CheckList(checks: model.project.audit())
            }
            Block(title: "Gravação na central") {
                Text("Este aplicativo não grava nada na central nem gera pacotes instaláveis. Ele serve para analisar, projetar e simular.")
                    .foregroundStyle(.secondary)
                HStack {
                    Button("Personalizar e testar") { model.section = .customization }.buttonStyle(.borderedProminent)
                    Button("Abrir emulador real") { model.section = .emulator }
                    Button("Importar firmware…") { model.importFirmware() }
                }
            }
        }
    }
}

struct FirmwareView: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        if let fw = model.firmware {
            Page {
                Block(title: fw.name) {
                    FactRow(name: "Versão", value: "\(fw.customerVersion ?? "ausente") (interna \(fw.internalVersion ?? "ausente"))")
                    FactRow(name: "PACK_TYPE", value: fw.packType ?? "ausente")
                    FactRow(name: "Kernel", value: fw.kernel ?? "não incluído ou formato desconhecido")
                    FactRow(name: "Conteúdo", value: "\(fw.archive.entries.count) entradas, \(fw.byteCount.formatted(.byteCount(style: .file)))")
                    FactRow(name: "Texturas localizadas", value: fw.textureScanError ?? "\(fw.textures.count)")
                    FactRow(name: "SHA-256", value: fw.sha256)
                    HStack {
                        Button("Guardar cópia verificada") { model.backUpFirmware() }.buttonStyle(.borderedProminent)
                        Button("Importar outro…") { model.importFirmware() }
                    }.padding(.top, 6)
                }
                Block(title: "Compatibilidade com a \(model.project.unit.partNumber)") {
                    CheckList(checks: Compatibility.check(fw, for: model.project.unit))
                    Text("Passar nestas verificações não autoriza a instalação.").font(.callout).foregroundStyle(.secondary)
                }
            }
        } else { EmptyFirmware() }
    }
}

struct EmptyFirmware: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        ContentUnavailableView {
            Label("Nenhum firmware importado", systemImage: "shippingbox")
        } description: {
            Text("Importe um pacote .tar da família STD+ que você tenha obtido legitimamente. O arquivo é só lido.")
        } actions: { Button("Importar firmware…") { model.importFirmware() }.buttonStyle(.borderedProminent) }
    }
}

struct ResourcesView: View {
    @Environment(StudioModel.self) private var model
    @State private var mode = 0
    @State private var query = ""
    @State private var category: TextureCategory?
    @State private var texture: TextureDescriptor?
    @State private var file: String?
    @State private var zoom: ZoomImage?
    private func cgimage(_ fw: FirmwarePackage, _ t: TextureDescriptor) -> CGImage? {
        if let e = model.graphicsEdits[t.name] { return e.image }
        if let px = try? fw.pixels(t) { return ImageTools.image(rgba: px, width: t.width, height: t.height) }
        return nil
    }
    private func openZoom(_ fw: FirmwarePackage, _ t: TextureDescriptor) {
        if let img = cgimage(fw, t) { zoom = ZoomImage(title: "\(t.name) · \(t.width) × \(t.height)", image: img) }
    }
    var body: some View {
        if let fw = model.firmware {
            HSplitView {
                Group { if mode == 0 { grid(fw) } else { files(fw) } }.frame(minWidth: 560, maxWidth: .infinity, maxHeight: .infinity)
                detail(fw).frame(minWidth: 300, idealWidth: 340, maxWidth: 440, maxHeight: .infinity)
            }
            .overlay { if let z = zoom { FullscreenImageView(item: z) { zoom = nil } } }
            .searchable(text: $query, prompt: "Filtrar por nome")
            .toolbar {
                Picker("", selection: $mode) { Text("Texturas").tag(0); Text("Arquivos").tag(1) }.pickerStyle(.segmented)
                if mode == 0 {
                    Picker("Categoria", selection: $category) {
                        Text("Todas").tag(TextureCategory?.none)
                        ForEach(TextureCategory.allCases, id: \.self) { Text($0.rawValue).tag(TextureCategory?.some($0)) }
                    }
                    Button("Restaurar tudo") { model.clearAllGraphics() }.disabled(model.graphicsEdits.isEmpty)
                    Button("Gerar pacote gráfico-only…") { model.generateGraphicsPackage() }
                        .disabled(!model.hasGraphicsToPackage)
                }
                Menu("Extrair…") {
                    Button("Arquivos e SHA-256") { model.exportFirmware(pngToo: false) }
                    Button("Arquivos, SHA-256 e texturas em PNG") { model.exportFirmware(pngToo: true) }
                }
            }
            .alert("Extração concluída", isPresented: Binding(get: { model.lastExport != nil }, set: { if !$0 { model.lastExport = nil } })) {
                Button("OK") { model.lastExport = nil }
            } message: { Text(model.lastExport ?? "") }
            .alert("Pacote gráfico-only gerado", isPresented: Binding(get: { model.lastPackage != nil }, set: { if !$0 { model.lastPackage = nil } })) {
                Button("OK") { model.lastPackage = nil }
            } message: { Text(model.lastPackage ?? "") }
        } else { EmptyFirmware() }
    }
    private func matches(_ t: TextureDescriptor) -> Bool {
        (query.isEmpty || t.name.localizedCaseInsensitiveContains(query))
            && (category == nil || TextureClassifier.category(t.name) == category)
    }
    private func grid(_ fw: FirmwarePackage) -> some View {
        let shown = fw.textures.filter(matches)
        return ScrollView {
            LazyVGrid(columns: [.init(.adaptive(minimum: 130), spacing: 12)], spacing: 12) {
                ForEach(shown) { t in
                    Button { texture = t } label: {
                        VStack(spacing: 6) {
                            ZStack(alignment: .topTrailing) {
                                if let e = model.graphicsEdits[t.name] {
                                    Image(decorative: e.image, scale: 1).resizable().scaledToFit().frame(height: 84).background(Color(white: 0.35))
                                } else {
                                    TextureImage(fw: fw, texture: t).frame(height: 84)
                                }
                                if model.graphicsEdits[t.name] != nil {
                                    Image(systemName: "pencil.circle.fill").foregroundStyle(.white, .blue).padding(3)
                                }
                            }
                            Text(t.name).font(.caption).lineLimit(1).truncationMode(.middle)
                        }.padding(8).frame(maxWidth: .infinity)
                            .background(texture == t ? Color.accentColor.opacity(0.2) : .clear, in: .rect(cornerRadius: 8)).contentShape(.rect)
                    }.buttonStyle(.plain)
                    .help("Duplo-clique para ver em tela cheia")
                    .simultaneousGesture(TapGesture(count: 2).onEnded { openZoom(fw, t) })
                    .contextMenu { Button("Ver em tela cheia") { openZoom(fw, t) } }
                }
            }.padding(16)
            if shown.isEmpty { ContentUnavailableView("Nada nesta categoria", systemImage: "photo").padding(40) }
        }
        .overlay(alignment: .bottom) {
            Text("\(shown.count) de \(fw.textures.count) texturas · \(model.graphicsEdits.count) trocadas")
                .font(.caption).foregroundStyle(.secondary).padding(6).background(.regularMaterial, in: .capsule).padding(8)
        }
    }
    private func files(_ fw: FirmwarePackage) -> some View {
        Table(fw.archive.entries.filter { query.isEmpty || $0.path.localizedCaseInsensitiveContains(query) }, selection: $file) {
            TableColumn("Caminho", value: \.path)
            TableColumn("Tipo") { Text($0.kind.rawValue) }.width(70)
            TableColumn("Tamanho") { Text($0.size.formatted(.byteCount(style: .file))).monospacedDigit() }.width(90)
        }
    }
    @ViewBuilder private func detail(_ fw: FirmwarePackage) -> some View {
        if mode == 0, let t = texture {
            Form {
                SwiftUI.Section(t.name) {
                    LabeledContent("Categoria", value: TextureClassifier.category(t.name).rawValue)
                    LabeledContent("Dimensões", value: "\(t.width) × \(t.height)")
                    LabeledContent("Formato", value: "\(t.format.label)\(t.compressed ? ", RLE" : "")")
                    LabeledContent("Tamanho máximo", value: "\(t.byteBudget) bytes")
                }
                SwiftUI.Section("Antes e depois") {
                    HStack(spacing: 10) {
                        VStack(spacing: 4) { Text("Original").font(.caption).foregroundStyle(.secondary); TextureImage(fw: fw, texture: t).frame(height: 96) }
                        Image(systemName: "arrow.right").foregroundStyle(.secondary)
                        VStack(spacing: 4) {
                            Text("Nova").font(.caption).foregroundStyle(.secondary)
                            if let e = model.graphicsEdits[t.name] {
                                Image(decorative: e.image, scale: 1).resizable().scaledToFit().frame(height: 96).background(Color(white: 0.35))
                            } else {
                                ContentUnavailableView("sem troca", systemImage: "square.dashed").frame(height: 96)
                            }
                        }
                    }.frame(maxWidth: .infinity)
                    HStack {
                        Button("Trocar imagem…") { model.editGraphic(t) }.buttonStyle(.borderedProminent)
                        Button("Restaurar original") { model.clearGraphic(t.name) }.disabled(model.graphicsEdits[t.name] == nil)
                    }
                    Button { openZoom(fw, t) } label: { Label("Ver em tela cheia", systemImage: "arrow.up.left.and.arrow.down.right") }
                    if let e = model.graphicsEdits[t.name] {
                        Label(e.check.fits ? "Cabe no espaço original" : "Não cabe no espaço original", systemImage: e.check.fits ? "checkmark.circle.fill" : "xmark.octagon.fill")
                            .foregroundStyle(e.check.fits ? .green : .red)
                        Text(e.check.sizeMatches ? "\(e.check.encodedSize) de \(e.check.budget) bytes." : "A imagem tem \(e.width) × \(e.height); precisa ter \(t.width) × \(t.height).")
                            .font(.callout).foregroundStyle(.secondary)
                    }
                    Text("As trocas ficam só na sessão. O firmware importado não é alterado e nada é gravado na central.").font(.callout).foregroundStyle(.secondary)
                }
            }.formStyle(.grouped)
        } else if mode == 1, let path = file, let e = fw.archive.entry(path) {
            Form {
                SwiftUI.Section(e.name) {
                    LabeledContent("Caminho", value: e.path)
                    LabeledContent("Permissões", value: String(e.mode, radix: 8))
                    if !e.linkName.isEmpty { LabeledContent("Aponta para", value: e.linkName) }
                }
                if e.kind == .file { SwiftUI.Section("Conteúdo") { Text(preview(fw, e)).font(.system(.caption, design: .monospaced)).textSelection(.enabled) } }
            }.formStyle(.grouped)
        } else {
            ContentUnavailableView("Nenhum item selecionado", systemImage: "photo", description: Text("Escolha um item da lista para ver os detalhes."))
        }
    }
    private func preview(_ fw: FirmwarePackage, _ e: TarEntry) -> String {
        let head = fw.archive.contents(of: e).prefix(4096)
        if !head.contains(0), let s = String(data: head, encoding: .utf8) { return s }
        return stride(from: 0, to: min(head.count, 256), by: 8).map { o in
            String(format: "%04X  ", o) + head.dropFirst(o).prefix(8).map { String(format: "%02X", $0) }.joined(separator: " ")
        }.joined(separator: "\n")
    }
}
struct TextureImage: View {
    let fw: FirmwarePackage
    let texture: TextureDescriptor
    var body: some View {
        if let px = try? fw.pixels(texture), let image = ImageTools.image(rgba: px, width: texture.width, height: texture.height) {
            Image(decorative: image, scale: 1).resizable().scaledToFit()
                .background(Color(white: 0.35))
        } else {
            Label("Ilegível", systemImage: "exclamationmark.triangle").foregroundStyle(.orange).frame(maxHeight: .infinity)
        }
    }
}
struct ZoomImage: Identifiable { let id = UUID(); let title: String; let image: CGImage }
struct FullscreenImageView: View {
    let item: ZoomImage
    var close: () -> Void
    @State private var scale: CGFloat = 1
    @State private var offset: CGSize = .zero
    var body: some View {
        ZStack {
            Color.black.opacity(0.97).ignoresSafeArea().onTapGesture { close() }
            Image(decorative: item.image, scale: 1).resizable().interpolation(.high).scaledToFit()
                .scaleEffect(scale).offset(offset).padding(40)
                .gesture(MagnificationGesture().onChanged { scale = max(1, min(8, $0)) }
                    .onEnded { _ in if scale < 1.05 { scale = 1; offset = .zero } })
                .simultaneousGesture(DragGesture().onChanged { if scale > 1 { offset = $0.translation } })
                .onTapGesture(count: 2) { withAnimation { scale = scale > 1 ? 1 : 2; offset = .zero } }
            VStack {
                HStack {
                    Text(item.title).font(.callout).foregroundStyle(.white.opacity(0.85))
                        .padding(.horizontal, 10).padding(.vertical, 6).background(.black.opacity(0.4), in: .capsule)
                    Spacer()
                    Button { close() } label: { Image(systemName: "xmark.circle.fill").font(.title) .foregroundStyle(.white.opacity(0.9)) }
                        .buttonStyle(.plain).keyboardShortcut(.cancelAction)
                }
                Spacer()
                Text("Rolar/pinçar para zoom · duplo-clique alterna · Esc ou clicar no fundo fecha")
                    .font(.caption).foregroundStyle(.white.opacity(0.5))
            }.padding(20)
        }
    }
}

struct CompareView: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        if let a = model.firmware {
            VStack(alignment: .leading, spacing: 0) {
                HStack {
                    VStack(alignment: .leading, spacing: 4) {
                        Text("Original: \(a.name)")
                        Text("Modificado: \(model.comparison?.name ?? "nenhum")").foregroundStyle(.secondary)
                    }
                    Spacer()
                    Button("Escolher modificado…") { model.importComparison() }.buttonStyle(.borderedProminent)
                }.padding(20)
                Divider()
                if model.comparison == nil {
                    ContentUnavailableView("Falta o segundo pacote", systemImage: "arrow.left.arrow.right", description: Text("Escolha o pacote modificado para listar as diferenças.")).frame(maxWidth: .infinity, maxHeight: .infinity)
                } else if model.changes.isEmpty, !model.busy {
                    ContentUnavailableView("Conteúdo idêntico", systemImage: "equal.circle", description: Text("Nenhum arquivo foi adicionado, removido ou modificado.")).frame(maxWidth: .infinity, maxHeight: .infinity)
                } else {
                    Table(model.changes) {
                        TableColumn("Mudança") { Text($0.kind.rawValue) }.width(90)
                        TableColumn("Arquivo", value: \.path)
                        TableColumn("Antes") { Text($0.oldSize?.formatted(.byteCount(style: .file)) ?? "") }.width(80)
                        TableColumn("Depois") { Text($0.newSize?.formatted(.byteCount(style: .file)) ?? "") }.width(80)
                        TableColumn("Risco") { c in if c.isCritical { Label("Crítico", systemImage: "exclamationmark.triangle.fill").foregroundStyle(.red) } }.width(90)
                    }
                    let critical = model.changes.filter(\.isCritical).count
                    Text("\(model.changes.count) diferenças, \(critical) em partes críticas").font(.callout).foregroundStyle(.secondary).padding(12)
                }
            }
        } else { EmptyFirmware() }
    }
}

struct VersionsView: View {
    @Environment(StudioModel.self) private var model
    @State private var note = ""
    @State private var doomed: VersionRecord?
    var body: some View {
        VStack(spacing: 0) {
            HStack {
                TextField("O que mudou nesta versão", text: $note).textFieldStyle(.roundedBorder).onSubmit(save)
                Button("Salvar versão", action: save).buttonStyle(.borderedProminent)
            }.padding(20)
            Divider()
            if model.records.isEmpty {
                ContentUnavailableView("Nenhuma versão salva", systemImage: "clock.arrow.circlepath", description: Text("Salve uma versão antes de mudanças grandes para poder voltar a ela.")).frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                List(model.records) { r in
                    HStack(spacing: 14) {
                        Image(systemName: r.kind == .project ? "square.on.square.dashed" : "shippingbox").foregroundStyle(.secondary).frame(width: 22)
                        VStack(alignment: .leading, spacing: 3) {
                            Text(r.note.isEmpty ? r.name : "\(r.name): \(r.note)")
                            Text("\(r.created.formatted(date: .abbreviated, time: .shortened)), \(r.size.formatted(.byteCount(style: .file))), \(r.sha256.prefix(12))")
                                .font(.callout).foregroundStyle(.secondary)
                        }
                        Spacer()
                        Button(r.kind == .project ? "Restaurar" : "Abrir") { model.restore(r) }
                        Button("Apagar", role: .destructive) { doomed = r }
                    }.padding(.vertical, 6)
                }
            }
        }
        .confirmationDialog("Apagar esta versão?", isPresented: Binding(get: { doomed != nil }, set: { if !$0 { doomed = nil } }), presenting: doomed) { r in
            Button("Apagar versão", role: .destructive) { model.remove(r) }
        } message: { r in Text("\(r.name) será apagada do Mac e não poderá ser recuperada.") }
    }
    private func save() { model.saveVersion(note: note); note = "" }
}

struct RecoveryView: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        let plan = model.project.recovery
        Page {
            Block(title: "\(plan.steps.filter(\.done).count) de \(plan.steps.count) etapas com evidência") {
                Text(plan.isValidated
                     ? "Todas as etapas têm evidência registrada por você. Ainda assim, esta versão do aplicativo não possui gravação."
                     : "Nenhuma gravação real deve ser feita antes de concluir todas. Registre em cada etapa a prova obtida, como um hash ou o local do arquivo.")
                    .foregroundStyle(.secondary)
            }
            ForEach(Array(plan.steps.enumerated()), id: \.element.id) { i, s in
                HStack(alignment: .top, spacing: 14) {
                    Image(systemName: s.done ? "checkmark.circle.fill" : "circle").foregroundStyle(s.done ? .green : .secondary).font(.title3)
                    VStack(alignment: .leading, spacing: 6) {
                        Text(s.title).fontWeight(.medium)
                        Text(s.why).foregroundStyle(.secondary)
                        TextField("Evidência", text: Binding(get: { s.evidence }, set: { v in model.edit("rec-\(s.id)") { $0.recovery.steps[i].evidence = v } }))
                            .textFieldStyle(.roundedBorder)
                    }
                }
            }
        }
    }
}

struct FindingsView: View {
    struct Item: Identifiable { let id: String; let verdict: String; let color: Color; let text: String }
    private let items: [Item] = [
        .init(id: "Trocar ícones, fundos e imagens", verdict: "Viável", color: .green, text: "O formato das texturas está documentado e o Studio o lê e codifica. A nova imagem precisa ter as mesmas dimensões e caber no tamanho original."),
        .init(id: "Trocar o logotipo de inicialização", verdict: "Viável", color: .green, text: "Fica em partição própria, em 800 × 480. O cabeçalho de 4 bytes da imagem oficial ainda não foi documentado, por isso não há exportação."),
        .init(id: "Mudar cores de texto e posições", verdict: "Condicional", color: .orange, text: "Estão compiladas dentro do programa de interface. Exigem alterar esse programa ou substituí-lo."),
        .init(id: "Criar telas novas", verdict: "Condicional", color: .orange, text: "Dependem de uma interface recriada. A do repositório de referência está incompleta: 1.849 de 9.580 funções."),
        .init(id: "Óleo e turbo sem OBD2", verdict: "Condicional", color: .orange, text: "A base 5532 LS tem nomes de campos para óleo e pressão. O envio e a unidade de cada sinal precisam de confirmação no Jetta."),
        .init(id: "Consumo médio", verdict: "Condicional", color: .orange, text: "Os quadros do computador de bordo seguem o mesmo caminho do óleo, com as mesmas dúvidas."),
        .init(id: "Velocidade, rotação e temperatura externa", verdict: "Em bancada", color: .orange, text: "Há um leitor passivo para esses sinais. A chegada deles ao rádio do Jetta ainda precisa de confirmação."),
        .init(id: "CarPlay sem fio nativo", verdict: "Sem evidência", color: .red, text: "Nenhuma fonte analisada mostra um rádio Wi-Fi na placa, e o sistema documentado usa CarPlay por USB. O caminho realista é um adaptador externo na porta USB."),
        .init(id: "Software da central e backup", verdict: "5532 informada", color: .secondary, text: "A variante física segue por confirmar. A referência 5532 LS e a UI23.1 de bancada são arquivos distintos. A restauração completa e a instalação da nova interface ainda precisam de validação."),
    ]
    var body: some View {
        Page {
            Text("Conclusões da análise do repositório dmaniaa/rcd330-fw, commit 06d3cc3. Nenhuma foi testada na sua central.").foregroundStyle(.secondary)
            VStack(spacing: 0) {
                ForEach(items) { i in
                    HStack(alignment: .firstTextBaseline, spacing: 16) {
                        VStack(alignment: .leading, spacing: 4) { Text(i.id).fontWeight(.medium); Text(i.text).foregroundStyle(.secondary) }
                            .frame(maxWidth: .infinity, alignment: .leading)
                        Text(i.verdict).fontWeight(.medium).foregroundStyle(i.color).frame(width: 120, alignment: .trailing)
                    }.padding(.vertical, 12)
                    if i.id != items.last?.id { Divider() }
                }
            }
        }
    }
}
