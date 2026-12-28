cask "ownbox" do
  arch arm: "arm64", intel: "amd64"

  version "@VERSION@"
  sha256 arm:   "@SHA256_ARM64@",
         intel: "@SHA256_AMD64@"

  url "https://github.com/@OWNBOX_REPOSITORY@/releases/download/#{version}/OwnBox-#{version}-macos-#{arch}.zip"
  name "OwnBox"
  desc "Cross-platform GUI proxy utility powered by sing-box"
  homepage "https://github.com/@OWNBOX_REPOSITORY@"

  # The app needs macOS 14.4 (Qt 6.12); Homebrew has no minor-version floor, and LSMinimumSystemVersion refuses 14.0-14.3.
  depends_on macos: :sonoma

  app "OwnBox/OwnBox.app"

  # Releases are ad-hoc signed, not notarized, so Gatekeeper refuses a quarantined first launch.
  postflight_steps do
    run "/usr/bin/xattr",
        args:         ["-dr", "com.apple.quarantine", "{{appdir}}/OwnBox.app"],
        print_stderr: false
  end

  zap trash: "~/Library/Preferences/OwnBox"

  caveats <<~EOS
    OwnBox is not notarized by Apple. This cask removes the quarantine attribute
    from #{appdir}/OwnBox.app so that it opens without a Gatekeeper prompt.

    Tun mode asks for your password to make OwnBoxCore setuid root. Each upgrade
    replaces the app, so OwnBox asks again after it.
  EOS
end
