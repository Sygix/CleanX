%global debug_package %{nil}
%global __os_install_post %{nil}
%global _build_id_links none
%global _binary_payload w19.zstdio
%global source_date_epoch_from_changelog 0
%global __provides_exclude_from ^%{_libexecdir}/cleanx/libwgpu_native\\.so$
%global __requires_exclude ^libwgpu_native\\.so\\(\\)\\(64bit\\)$

Name:           cleanx
Version:        %{cleanx_version}
Release:        1
Summary:        Analyze disk usage and clean up files
License:        AGPL-3.0-or-later AND MIT AND (Apache-2.0 OR MIT)
URL:            https://github.com/Sygix/CleanX
Source0:        %{name}-%{version}-payload.tar.gz
ExclusiveArch:  x86_64
Requires:       libvulkan.so.1()(64bit)
Recommends:     polkit

%description
Explore disk usage as a list and a treemap, find the largest files, and
review items before moving them to the trash.

%install
tar -xzf "%{SOURCE0}" -C "%{buildroot}"

%files
%defattr(-,root,root,-)
%{_bindir}/cleanx
%dir %{_libexecdir}/cleanx
%{_libexecdir}/cleanx/cleanx
%{_libexecdir}/cleanx/cleanx-reader
%{_libexecdir}/cleanx/libwgpu_native.so
%{_datadir}/applications/cleanx.desktop
%dir %{_datadir}/licenses/%{name}
%license %{_datadir}/licenses/%{name}/*
