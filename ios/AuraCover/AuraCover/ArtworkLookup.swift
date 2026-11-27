import Foundation
import UIKit

struct ArtworkResult {
    let image: UIImage
    let source: String
}

enum ArtworkLookupError: Error { case noMatch, invalidImage }

final class ArtworkLookup {
    private let session: URLSession = {
        let config = URLSessionConfiguration.ephemeral
        config.timeoutIntervalForRequest = 12
        config.httpAdditionalHeaders = [
            "User-Agent": "Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X)",
            "Referer": "https://music.163.com/"
        ]
        return URLSession(configuration: config)
    }()

    func find(title: String, artist: String, album: String) async throws -> ArtworkResult {
        if let result = try? await netease(title: title, artist: artist, album: album) {
            return result
        }
        if let result = try? await apple(title: title, artist: artist, album: album) {
            return result
        }
        throw ArtworkLookupError.noMatch
    }

    private func netease(title: String, artist: String, album: String) async throws -> ArtworkResult {
        var parts = URLComponents(string: "https://music.163.com/api/search/get/web")!
        parts.queryItems = [
            .init(name: "csrf_token", value: ""),
            .init(name: "s", value: "\(title) \(artist)"),
            .init(name: "type", value: "1"), .init(name: "offset", value: "0"),
            .init(name: "total", value: "true"), .init(name: "limit", value: "8")
        ]
        let (searchData, _) = try await session.data(from: parts.url!)
        let response = try JSONDecoder().decode(NeteaseSearchResponse.self, from: searchData)
        guard let song = bestNetease(response.result?.songs ?? [], title: title,
                                     artist: artist, album: album) else {
            throw ArtworkLookupError.noMatch
        }

        var detail = URLComponents(string: "https://music.163.com/api/song/detail/")!
        detail.queryItems = [.init(name: "ids", value: "[\(song.id)]")]
        let (detailData, _) = try await session.data(from: detail.url!)
        let decoded = try JSONDecoder().decode(NeteaseDetailResponse.self, from: detailData)
        guard let text = decoded.songs.first?.album.picUrl, let url = URL(string: text) else {
            throw ArtworkLookupError.noMatch
        }
        return ArtworkResult(image: try await download(url), source: "NETEASE CLOUD MUSIC")
    }

    private func apple(title: String, artist: String, album: String) async throws -> ArtworkResult {
        var parts = URLComponents(string: "https://itunes.apple.com/search")!
        parts.queryItems = [.init(name: "term", value: "\(title) \(artist)"),
                            .init(name: "entity", value: "song"),
                            .init(name: "limit", value: "10"),
                            .init(name: "country", value: "CN")]
        let (data, _) = try await session.data(from: parts.url!)
        let response = try JSONDecoder().decode(AppleSearchResponse.self, from: data)
        guard let item = bestApple(response.results, title: title, artist: artist, album: album),
              let rawURL = item.artworkUrl100,
              let url = URL(string: rawURL.replacingOccurrences(of: "100x100", with: "300x300")) else {
            throw ArtworkLookupError.noMatch
        }
        return ArtworkResult(image: try await download(url), source: "APPLE PUBLIC SEARCH")
    }

    private func download(_ url: URL) async throws -> UIImage {
        let (data, _) = try await session.data(from: url)
        guard let image = UIImage(data: data) else { throw ArtworkLookupError.invalidImage }
        return image
    }

    private func normalized(_ value: String) -> String {
        value.folding(options: [.caseInsensitive, .diacriticInsensitive], locale: .current)
            .replacingOccurrences(of: " ", with: "")
            .replacingOccurrences(of: "-", with: "")
            .replacingOccurrences(of: "'", with: "")
            .lowercased()
    }

    private func score(name: String, artistName: String, albumName: String,
                       title: String, artist: String, album: String) -> Int {
        let n = normalized(name), t = normalized(title)
        let ar = normalized(artistName), wantedArtist = normalized(artist)
        let al = normalized(albumName), wantedAlbum = normalized(album)
        var value = n == t ? 80 : (n.contains(t) || t.contains(n) ? 45 : 0)
        if !wantedArtist.isEmpty { value += ar.contains(wantedArtist) || wantedArtist.contains(ar) ? 35 : 0 }
        if !wantedAlbum.isEmpty { value += al == wantedAlbum ? 20 : (al.contains(wantedAlbum) ? 8 : 0) }
        return value
    }

    private func bestNetease(_ songs: [NeteaseSong], title: String, artist: String,
                             album: String) -> NeteaseSong? {
        songs.max { lhs, rhs in
            score(name: lhs.name, artistName: lhs.artists.map(\.name).joined(separator: " "),
                  albumName: lhs.album.name, title: title, artist: artist, album: album) <
            score(name: rhs.name, artistName: rhs.artists.map(\.name).joined(separator: " "),
                  albumName: rhs.album.name, title: title, artist: artist, album: album)
        }.flatMap {
            score(name: $0.name, artistName: $0.artists.map(\.name).joined(separator: " "),
                  albumName: $0.album.name, title: title, artist: artist, album: album) >= 70 ? $0 : nil
        }
    }

    private func bestApple(_ songs: [AppleSong], title: String, artist: String,
                           album: String) -> AppleSong? {
        songs.max { lhs, rhs in
            score(name: lhs.trackName, artistName: lhs.artistName,
                  albumName: lhs.collectionName ?? "", title: title, artist: artist, album: album) <
            score(name: rhs.trackName, artistName: rhs.artistName,
                  albumName: rhs.collectionName ?? "", title: title, artist: artist, album: album)
        }
    }
}

private struct NeteaseSearchResponse: Decodable { let result: NeteaseResult? }
private struct NeteaseResult: Decodable { let songs: [NeteaseSong]? }
private struct NeteaseSong: Decodable {
    let id: Int; let name: String; let artists: [NeteaseArtist]; let album: NeteaseAlbum
}
private struct NeteaseArtist: Decodable { let name: String }
private struct NeteaseAlbum: Decodable { let name: String; let picUrl: String? }
private struct NeteaseDetailResponse: Decodable { let songs: [NeteaseSong] }
private struct AppleSearchResponse: Decodable { let results: [AppleSong] }
private struct AppleSong: Decodable {
    let trackName: String; let artistName: String; let collectionName: String?; let artworkUrl100: String?
}
