import SwiftUI
import StudioCore

private func fileSize(_ bytes: Int) -> String {
    ByteCountFormatter.string(fromByteCount: Int64(bytes), countStyle: .file)
}

private struct WorkbenchPage<Content: View>: View {
    let title: String
    let detail: String
    @ViewBuilder let content: () -> Content

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 24) {
                VStack(alignment: .leading, spacing: 6) {
                    Text(title).font(.largeTitle.bold())
                    Text(detail).foregroundStyle(.secondary).font(.body)
                }
                content()
            }
            .padding(32).frame(maxWidth: 1060, alignment: .leading).frame(maxWidth: .infinity)
        }
    }
}

private struct FileDigest: View {
    let hash: String

    var body: some View {
        HStack(spacing: 6) {
            Text("SHA-256").font(.caption)
            Text(String(hash.prefix(10)) + "…" + String(hash.suffix(8)))
                .font(.caption.monospaced()).lineLimit(1)
            Button {
                NSPasteboard.general.clearContents()
                NSPasteboard.general.setString(hash, forType: .string)
            } label: { Image(systemName: "doc.on.doc") }
                .buttonStyle(.borderless).help("Copiar SHA-256 completo")
                .accessibilityLabel("Copiar SHA-256 completo")
        }.foregroundStyle(.secondary).help(hash)
    }
}

struct PackagesView: View {
    @Environment(FirmwareWorkspace.self) private var model
    var body: some View {
        WorkbenchPage(title: "Firmware e interface",
                      detail: "Arraste os dois TARs para a janela ou escolha cada arquivo. O Studio identifica as versões pelo conteúdo.") {
            HStack(alignment: .top, spacing: 18) {
                PackageSlot(role: .original)
                PackageSlot(role: .ui23)
            }
            if let diff = model.pair.comparison {
                VStack(alignment: .leading, spacing: 16) {
                    HStack {
                        VStack(alignment: .leading, spacing: 5) {
                            Text("\(diff.changes.count) diferenças").font(.title2.bold())
                            Text("\(diff.identical) arquivos iguais  ·  \(diff.critical) diferenças em componentes críticos")
                                .foregroundStyle(.secondary)
                        }
                        Spacer()
                        Button("Ver comparação") { model.section = .compare }
                            .buttonStyle(.borderedProminent).controlSize(.large)
                    }
                    if !model.pair.verified {
                        Label("Comparação disponível. Para exportar a UI23 ou gerar o TAR do emulador, use os dois arquivos de referência.", systemImage: "exclamationmark.triangle")
                            .foregroundStyle(.orange)
                    }
                }
            } else {
                HStack(spacing: 12) {
                    Image(systemName: "arrow.left.arrow.right").foregroundStyle(.secondary)
                    Text(model.pair.inputs.isEmpty ? "A comparação começa assim que os dois TARs forem importados."
                        : "Escolha o segundo TAR para comparar.").foregroundStyle(.secondary)
                    Spacer()
                    if model.pair.inputs.isEmpty {
                        Button("Abrir os dois TARs…") { model.choose() }
                            .buttonStyle(.borderedProminent).controlSize(.large)
                    }
                }
            }
            Divider()
            HStack {
                if model.projectURLs.count == 2 {
                    Button { model.load(model.projectURLs) } label: {
                        Label("Usar TARs do projeto", systemImage: "folder")
                    }
                    .help("Carregar a 5532 LS e a UI23.1 da pasta do emulador")
                }
                Spacer()
                Label("Os originais são abertos em modo de leitura.", systemImage: "lock")
                    .foregroundStyle(.secondary).font(.callout)
            }
        }
    }
}

private struct PackageSlot: View {
    @Environment(FirmwareWorkspace.self) private var model
    let role: PackageRole
    private var stock: Bool { role == .original }

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack(spacing: 12) {
                Image(systemName: stock ? "cpu" : "display")
                    .font(.system(size: 26, weight: .medium))
                    .foregroundStyle(stock ? Color.blue : Color.teal)
                    .frame(width: 40, height: 40)
                VStack(alignment: .leading, spacing: 2) {
                    Text(role.rawValue).font(.title2.bold())
                    Text(stock ? "Firmware de fábrica" : "Interface Discover Pro")
                        .font(.callout).foregroundStyle(.secondary)
                }
                Spacer()
            }
            Divider()
            if let input = model.pair.inputs[role] {
                VStack(alignment: .leading, spacing: 10) {
                    Text(input.package.name).lineLimit(1).truncationMode(.middle)
                        .font(.body.weight(.medium)).help(input.url.path)
                    Text("\(fileSize(input.package.byteCount))  ·  \(input.package.archive.entries.count) entradas")
                        .foregroundStyle(.secondary).monospacedDigit()
                    FileDigest(hash: input.package.sha256)
                    if input.verified {
                        Label("Referência conferida", systemImage: "checkmark.circle.fill")
                            .foregroundStyle(.green).font(.callout.weight(.medium))
                    } else {
                        Label("SHA-256 diferente da referência", systemImage: "exclamationmark.triangle")
                            .foregroundStyle(.orange).font(.callout)
                    }
                }.frame(maxWidth: .infinity, minHeight: 112, alignment: .leading)
                HStack {
                    Button("Trocar…") { model.choose(role) }
                    if input.verified {
                        Button("Emular") { model.showEmulator(input.url) }
                    }
                    Spacer()
                    Button { NSWorkspace.shared.activateFileViewerSelecting([input.url]) } label: {
                        Image(systemName: "folder")
                    }.help("Mostrar no Finder")
                    Button { model.remove(role) } label: { Image(systemName: "xmark") }
                        .help("Retirar da comparação sem apagar o TAR")
                }
            } else {
                Button { model.choose(role) } label: {
                    VStack(spacing: 12) {
                        Image(systemName: "doc.badge.plus").font(.system(size: 28, weight: .light))
                        Text(stock ? "Adicionar a 5532 LS" : "Adicionar a UI23.1").font(.headline)
                    }
                    .frame(maxWidth: .infinity, minHeight: 112)
                    .contentShape(Rectangle())
                    .overlay(RoundedRectangle(cornerRadius: 9).strokeBorder(.secondary.opacity(0.45),
                        style: StrokeStyle(lineWidth: 1, dash: [5, 4])))
                }.buttonStyle(.plain).foregroundStyle(.tint)
                Text(stock ? "VW PQ ROW LS  ·  6,5″" : "ARM / QEMU  ·  800 × 480")
                    .frame(height: 22).foregroundStyle(.secondary)
            }
        }
        .padding(20).frame(minWidth: 0, maxWidth: .infinity)
        .background(.background.secondary, in: .rect(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).strokeBorder(.separator.opacity(0.65)))
    }
}

private struct MissingPair: View {
    @Environment(FirmwareWorkspace.self) private var model
    var body: some View {
        ContentUnavailableView {
            Label("Faltam os pacotes de entrada", systemImage: "archivebox")
        } description: {
            Text("Selecione a 5532 LS e a UI23.1 para continuar.")
        } actions: {
            Button("Escolher pacotes TAR") { model.section = .firmware }.buttonStyle(.borderedProminent)
        }
    }
}

struct BuildFirmwareView: View {
    @Environment(FirmwareWorkspace.self) private var model
    var body: some View {
        @Bindable var workspace = model
        if model.pair.comparison == nil {
            MissingPair()
        } else {
            VStack(spacing: 0) {
                Picker("Destino", selection: $workspace.target) {
                    ForEach(FirmwareWorkspace.Target.allCases, id: \.self) { target in
                        Text(target.rawValue).tag(target)
                    }
                }.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 430).padding(.top, 22)
                if model.target == .headUnit {
                    HeadUnitView()
                } else {
                    GuestBuildView()
                }
            }
        }
    }
}

private struct HeadUnitView: View {
    @Environment(FirmwareWorkspace.self) private var model
    var body: some View {
        WorkbenchPage(title: "UI23 para a 187C", detail: "6RF 035 187 C   ·   HW 557   ·   5532 PQ ROW LS") {
            if let result = model.pair.nativeInspection {
                VStack(alignment: .leading, spacing: 13) {
                    HStack(spacing: 16) {
                        Label("Pasta UI23", systemImage: "folder").font(.title3.bold())
                        Spacer()
                        if model.nativeModules != nil {
                            Button("Exportar UI23…") { model.chooseNativeFolder() }
                                .buttonStyle(.borderedProminent).controlSize(.large)
                        }
                    }
                    Label("Somente para testes de bancada. Sem instalador USB.", systemImage: "exclamationmark.triangle.fill")
                        .foregroundStyle(.orange)
                    Divider()
                    status("cpu", "Aplicativo ARM", "Um único opt/hmi com a UI23 como menu principal. O executável original da 5532 fica de fora.")
                    status("square.stack.3d.up", "Recursos da 5532", "Bibliotecas, fontes e imagens selecionadas do TAR de referência.")
                    status("display", "QtCore 4.8.2", "Versão do emulador para a bancada. A compatibilidade com a Qt da central ainda precisa de validação.")
                    status("doc.text", "Manifesto", "integracao.json")
                    if model.nativeModules == nil {
                        Divider()
                        Label("Faltam os componentes de bancada nesta versão do Studio.", systemImage: "exclamationmark.triangle")
                            .foregroundStyle(.orange)
                    } else if let folder = model.nativeFolder {
                        Divider()
                        HStack(spacing: 12) {
                            Image(systemName: "checkmark.circle.fill").foregroundStyle(.green)
                            VStack(alignment: .leading, spacing: 4) {
                                Text("Pasta exportada").font(.headline)
                                Text(folder.path).lineLimit(1).truncationMode(.middle)
                                    .foregroundStyle(.secondary).help(folder.path)
                            }
                            Spacer()
                            Button("Ver no Finder") { NSWorkspace.shared.activateFileViewerSelecting([folder]) }
                        }
                    }
                }
                .padding(20).background(.background.secondary, in: .rect(cornerRadius: 14))
                VStack(alignment: .leading, spacing: 8) {
                    Text("Validação na central física").font(.headline)
                    Text("O antifurto original continua responsável pelo PIN. Falta confirmar o visor e o toque após a liberação e a prioridade do ParkPilot por ré, botão e proximidade.")
                        .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                    Text("Áudio, rádio, mídia, telefonia e dados do veículo ainda dependem dos serviços da central.")
                        .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                }
                DisclosureGroup("Comparação dos TARs de entrada") {
                    VStack(alignment: .leading, spacing: 12) {
                        status("cpu", "HMI de fábrica", "\(result.hmiLibraries.count) dependências analisadas")
                        status("arrow.triangle.branch", "Inicialização", "\(result.changedStartup.count) scripts da demonstração excluídos")
                        status("externaldrive", "Atualizador", "\(result.stockOnlyUpdater.count) arquivos da 5532 excluídos")
                        Button("Rever comparação") { model.section = .compare }
                    }
                    .padding(.top, 10)
                }
            } else {
                Label("Importe os dois TARs de referência para conferir a integração.", systemImage: "exclamationmark.triangle")
                Button("Escolher pacotes TAR") { model.section = .firmware }
            }
        }
    }

    private func status(_ symbol: String, _ title: String, _ value: String) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 12) {
            Image(systemName: symbol).foregroundStyle(.tint).frame(width: 22)
            Text(title).font(.headline).frame(width: 150, alignment: .leading)
            Text(value).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            Spacer()
        }
    }
}

private struct GuestBuildView: View {
    @Environment(FirmwareWorkspace.self) private var model
    var body: some View {
        if model.pair.comparison == nil {
            MissingPair()
        } else {
            WorkbenchPage(title: "5532 LS + UI23.1",
                          detail: "Teste as telas já integradas da UI23.1 com os serviços originais da 5532 em uma nova imagem ARM.") {
                VStack(spacing: 15) {
                    component("cpu", "Base 5532 LS", model.pair.inputs[.original]?.package.name ?? "")
                    Divider()
                    component("display", "Interface UI23.1", model.pair.inputs[.ui23]?.package.name ?? "")
                    Divider()
                    component("square.stack.3d.up", "Integração ARM", "Leitor VMF, visor virtual, fonte e gráficos da UI23.1")
                    Divider()
                    component("waveform.path.ecg", "Dados do veículo", "Duas viagens, consumo atual e temperatura do óleo quando disponíveis")
                }
                .padding(20).background(.background.secondary, in: .rect(cornerRadius: 14))
                HStack(alignment: .top, spacing: 10) {
                    Image(systemName: "info.circle.fill").foregroundStyle(.tint)
                    Text("Use este TAR somente no QEMU. A integração é parcial e mantém o aplicativo original da 5532. O pacote não contém o instalador USB da central.")
                        .fixedSize(horizontal: false, vertical: true)
                }
                Divider()
                if !model.pair.verified {
                    Label("Os TARs precisam corresponder às referências do projeto.", systemImage: "exclamationmark.triangle")
                        .foregroundStyle(.orange)
                    Button("Rever pacotes") { model.section = .firmware }
                } else if !model.hasAdapter {
                    Label("Faltam os módulos ARM do emulador. Abra a versão do Studio montada com jetta23-vmf e arm23-display.", systemImage: "exclamationmark.triangle")
                        .foregroundStyle(.orange)
                } else {
                    if let result = model.output {
                        HStack(alignment: .center, spacing: 14) {
                            Image(systemName: "checkmark.circle.fill").font(.largeTitle).foregroundStyle(.green)
                            VStack(alignment: .leading, spacing: 6) {
                                Text("TAR verificado  ·  \(fileSize(result.byteCount))").font(.headline)
                                Text(result.url.lastPathComponent).lineLimit(1).truncationMode(.middle).help(result.url.path)
                                FileDigest(hash: result.sha256)
                            }
                            Spacer()
                            Button("Mostrar no Finder") { NSWorkspace.shared.activateFileViewerSelecting([result.url]) }
                            Button("Emular TAR") { model.showEmulator(result.url) }.buttonStyle(.borderedProminent)
                        }
                    }
                    HStack {
                        Button("Rever comparação") { model.section = .compare }
                        Spacer()
                        Button("Abrir TAR gerado…") { model.openBuilt() }
                        if model.output == nil {
                            Button("Gerar TAR para QEMU…") { model.chooseDestination() }
                                .buttonStyle(.borderedProminent).controlSize(.large)
                        } else {
                            Button("Gerar outra cópia…") { model.chooseDestination() }
                        }
                    }
                }
            }
        }
    }

    private func component(_ icon: String, _ name: String, _ value: String) -> some View {
        HStack(spacing: 12) {
            Image(systemName: icon).font(.title3).foregroundStyle(.tint).frame(width: 28)
            Text(name).font(.headline).frame(width: 145, alignment: .leading)
            Text(value).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle).help(value)
            Spacer()
        }
    }
}

struct DifferencesView: View {
    @Environment(FirmwareWorkspace.self) private var model
    @State private var query = ""
    @State private var filter = Filter.all

    private enum Filter: String, CaseIterable {
        case all = "Todas", changed = "Alterados", added = "Só na UI23", removed = "Só na 5532", critical = "Críticos"
        func count(_ diff: PackageComparison) -> Int {
            switch self {
            case .all: return diff.changes.count
            case .changed: return diff.counts[.modified, default: 0]
            case .added: return diff.counts[.added, default: 0]
            case .removed: return diff.counts[.removed, default: 0]
            case .critical: return diff.critical
            }
        }
        func matches(_ item: FileChange) -> Bool {
            switch self {
            case .all: return true
            case .changed: return item.kind == .modified
            case .added: return item.kind == .added
            case .removed: return item.kind == .removed
            case .critical: return item.isCritical
            }
        }
    }

    var body: some View {
        if let diff = model.pair.comparison {
            let rows = diff.changes.filter {
                filter.matches($0) && (query.isEmpty || $0.path.localizedCaseInsensitiveContains(query))
            }
            VStack(alignment: .leading, spacing: 16) {
                HStack {
                    VStack(alignment: .leading, spacing: 4) {
                        Text("5532 LS → UI23.1").font(.title.bold())
                        Text("\(diff.identical) arquivos iguais  ·  \(diff.changes.count) diferenças")
                            .foregroundStyle(.secondary)
                    }
                    Spacer()
                    Button { model.exportReport() } label: { Label("Exportar JSON…", systemImage: "square.and.arrow.up") }
                    Button("Gerar firmware") { model.section = .generate }
                        .buttonStyle(.borderedProminent).controlSize(.large)
                        .disabled(!model.pair.verified)
                }
                Picker("Filtrar diferenças", selection: $filter) {
                    ForEach(Filter.allCases, id: \.self) { option in
                        Text("\(option.rawValue) (\(option.count(diff)))").tag(option)
                    }
                }.pickerStyle(.segmented).labelsHidden()
                TextField("Buscar caminho ou nome de arquivo", text: $query)
                    .textFieldStyle(.roundedBorder)
                Table(rows) {
                    TableColumn("Arquivo") { row in
                        HStack(spacing: 6) {
                            if row.isCritical {
                                Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(.orange)
                                    .help("Componente crítico do sistema")
                            }
                            Text(row.path).font(.system(.body, design: .monospaced))
                                .lineLimit(1).truncationMode(.middle).help(row.path)
                        }
                        .contextMenu {
                            Button("Copiar caminho") {
                                NSPasteboard.general.clearContents()
                                NSPasteboard.general.setString(row.path, forType: .string)
                            }
                        }
                    }
                    TableColumn("Diferença") { row in
                        switch row.kind {
                        case .added: Label("Só na UI23", systemImage: "plus.circle").foregroundStyle(.teal)
                        case .removed: Label("Só na 5532", systemImage: "minus.circle").foregroundStyle(.secondary)
                        case .modified: Label("Alterado", systemImage: "arrow.triangle.2.circlepath").foregroundStyle(.blue)
                        }
                    }.width(111)
                    TableColumn("5532 LS") { row in
                        Text(row.oldSize.map(fileSize) ?? "—").monospacedDigit()
                    }.width(91)
                    TableColumn("UI23.1") { row in
                        Text(row.newSize.map(fileSize) ?? "—").monospacedDigit()
                    }.width(91)
                }
                .overlay { if rows.isEmpty { ContentUnavailableView.search(text: query) } }
                HStack {
                    Text("\(rows.count) resultados")
                    Spacer()
                    Text("Conteúdo, tipo, destino de links e permissões").foregroundStyle(.secondary)
                }.font(.callout)
            }
            .padding(24)
        } else {
            MissingPair()
        }
    }
}
