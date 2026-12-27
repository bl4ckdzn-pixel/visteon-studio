import Foundation

public struct UnitProfile: Codable, Hashable, Sendable {
    public var partNumber = "6RF035187C"
    public var hardware = "557"
    public var firmware = "5516"
    public var bluetooth = "C210"
    public var carPlay = "210.81"
    public var androidAuto = "1.3.0"
    public var origin = "Volkswagen Voyage 2019"
    public var installedIn = "Volkswagen Jetta TSI 2014"
    /// Must be read from the unit. Never inferred.
    public var packType: String?
    public init() {}
}

public enum Evidence: String, Codable, Sendable {
    case verified = "Verificado no arquivo"
    case documented = "Documentado na referência"
    case inferred = "Inferido"
    case unknown = "Desconhecido"
}

public struct CheckResult: Identifiable, Hashable, Sendable {
    public enum Status: Int, Comparable, Sendable {
        case pass, unknown, warning, fail
        public static func < (a: Self, b: Self) -> Bool { a.rawValue < b.rawValue }
    }
    public let title: String
    public let status: Status
    public let detail: String
    public let evidence: Evidence
    public var id: String { title }
}

public enum Compatibility {
    public static func check(_ fw: FirmwarePackage, for unit: UnitProfile) -> [CheckResult] {
        var out: [CheckResult] = []
        func add(_ t: String, _ s: CheckResult.Status, _ d: String, _ e: Evidence) {
            out.append(.init(title: t, status: s, detail: d, evidence: e))
        }

        let missing = ["opt/stdplus.ini", "config.txt"].filter { fw.archive.entry($0) == nil }
            + (fw.archive.entries.contains { $0.path == "script" || $0.path.hasPrefix("script/") } ? [] : ["script/"])
        add("Estrutura do pacote", missing.isEmpty ? .pass : .fail,
            missing.isEmpty ? "Contém os três itens exigidos pelo atualizador original." : "Faltam: \(missing.joined(separator: ", ")).",
            .verified)

        let odd = fw.archive.entries.filter(\.isSuspicious)
        add("Caminhos internos", odd.isEmpty ? .pass : .fail,
            odd.isEmpty ? "Nenhum caminho absoluto ou com “..”." : "Caminhos anormais: \(odd.prefix(3).map(\.path).joined(separator: ", ")).", .verified)

        switch fw.packType {
        case "VW_MQB_PSS"?: add("Plataforma", .fail, "Pacote MQB. A sua central é PQ.", .verified)
        case let type? where type.hasPrefix("VW_PQ_PSS"): add("Plataforma", .pass, "Pacote PQ (\(type)).", .verified)
        case let type?: add("Plataforma", .fail, "PACK_TYPE desconhecido: \(type).", .verified)
        case nil: add("Plataforma", .fail, "PACK_TYPE ausente em opt/stdplus.ini.", .verified)
        }

        if let own = unit.packType, let type = fw.packType {
            add("Velocidade do CAN", own == type ? .pass : .fail,
                own == type ? "PACK_TYPE igual ao lido na central." : "Central: \(own). Pacote: \(type). O firmware do processador veicular é diferente.", .verified)
        } else {
            add("Velocidade do CAN", .unknown,
                "Existem versões PQ de 100 kbps (VW_PQ_PSS) e 500 kbps (VW_PQ_PSS_HS). O valor da sua central ainda não foi lido.", .unknown)
        }

        if let version = fw.customerVersion {
            add("Versão", version == unit.firmware ? .pass : .warning,
                version == unit.firmware ? "Mesma versão da central (\(version))." : "Pacote \(version); central \(unit.firmware). Não é uma cópia do seu sistema atual.", .verified)
        } else {
            add("Versão", .unknown, "Versão do cliente ausente em opt/stdplus.ini.", .unknown)
        }

        add("Hardware \(unit.hardware)", .unknown,
            "A referência documenta o hardware 555 para a 5515. Nenhuma fonte analisada confirma o \(unit.hardware).", .unknown)

        let vip = fw.archive.entry("vipImage.bin")?.size
        if fw.companionSignature || vip == 1_049_344 {
            add("Assinatura", .fail, "Pacote da família assinada (CR222). Use apenas para leitura; o Studio não contorna assinaturas.", .documented)
        } else {
            add("Assinatura", .pass, "Sem marca de pacote assinado. Isso não atesta a origem do arquivo.", .verified)
        }

        let risky = ["bootloader_update", "kernel_update", "vip_update", "bt_update"].filter { fw.updateFlags[$0] == true }
        add("Alcance da atualização", risky.isEmpty ? .pass : .warning,
            risky.isEmpty ? "Só a camada de aplicativos seria tocada." : "O pacote original regravaria também: \(risky.joined(separator: ", ")).", .verified)

        if let known = fw.knownBuild {
            let official = known.label.contains("oficial") || known.label.contains("referência")
            add("Origem", official ? .pass : .warning,
                official ? "Hash idêntico a \(known.label)." : "Hash reconhecido, mas não oficial: \(known.label).", .verified)
        } else {
            add("Origem", .warning, "Hash fora da lista de versões conhecidas. Confirme de onde veio o arquivo.", .verified)
        }
        return out
    }
}

public struct RecoveryStep: Codable, Identifiable, Hashable, Sendable {
    public let id: String
    public let title: String
    public let why: String
    public var evidence: String = ""
    public var done: Bool { !evidence.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }
}

public struct RecoveryPlan: Codable, Hashable, Sendable {
    public var steps: [RecoveryStep]
    public var isValidated: Bool { steps.allSatisfy(\.done) }
    /// No writer exists in this version, whatever the state of the checklist.
    public static let writerAvailable = false

    public init() {
        steps = [
            .init(id: "identity", title: "Ler a identidade completa da central", why: "PACK_TYPE, CANSPEED, hardware e versões definem qual firmware pertence a ela."),
            .init(id: "stock", title: "Obter a 5516 exata da central, por meio legítimo", why: "Restaurar com outra versão não é restaurar."),
            .init(id: "nand", title: "Copiar a memória NAND inteira (mtd0 a mtd5)", why: "Inclui bootloader, codificação e logotipo, que o pacote de atualização não traz."),
            .init(id: "verify", title: "Ler duas vezes e comparar os hashes", why: "Uma cópia não conferida não serve como backup."),
            .init(id: "vip", title: "Copiar firmware e DataFlash do processador veicular", why: "Ele controla energia, CAN e amplificador, e fica fora da NAND."),
            .init(id: "bench", title: "Montar bancada com fonte e console serial", why: "Uma central que não inicia só pode ser diagnosticada fora do carro."),
            .init(id: "drill", title: "Restaurar com sucesso uma central doadora idêntica", why: "Um procedimento nunca executado não está validado."),
        ]
    }
}
