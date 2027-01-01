#include <dcl/windows_bars.hpp>
#pragma once
#include "image_asset_fixtures.hpp"
#include <dcl/persistence.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include "png_image_fixtures.hpp"

namespace ImageFixture
{
	inline constexpr char Root[] = "00000000000000000000000000000001";
	inline constexpr char Images[] = "00000000000000000000000000000002";
	inline constexpr char Actions[] = "00000000000000000000000000000003";
	inline constexpr char First[] = "00000000000000000000000000000004";
	inline constexpr char Second[] = "00000000000000000000000000000005";

	template<std::size_t N>
	inline std::span<const std::byte> Bytes(const std::array<std::uint8_t, N>& Data)
	{
		return std::as_bytes(std::span(Data));
	}

	inline Dcl::TImageEntry Entry(std::span<const std::byte> Bytes, Dcl::TPixelSize Size = { 16, 16 })
	{
		const Dcl::TPngImageView R{ Size.Width, Size.Height, Bytes };
		return Dcl::TImageEntry(R);
	}

	inline Dcl::TImageCollection Collection()
	{
		const std::array Entries{ Entry(Bytes(DclTests::PngFixtures::Rgba)), Entry(Bytes(DclTests::PngFixtures::Ancillary)),
			Entry(Bytes(DclTests::PngFixtures::Rgba)) };
		return DclTests::SingleVariantImages(Entries);
	}

	inline Dcl::TImageCollection NativeCollection()
	{
		using namespace Dcl;
		std::vector<std::byte> Bgr(16 * 16 * 3), Bgra(16 * 16 * 4), Premultiplied(16 * 16 * 4), And(32), Xor(32);
		for (unsigned Y = 0; Y < 16; ++Y)
		{
			And[Y * 2] = And[Y * 2 + 1] = std::byte{ 0x33 };
			Xor[Y * 2] = Xor[Y * 2 + 1] = std::byte{ 0x55 };
		}
		for (unsigned I = 0; I < 256; ++I)
		{
			for (unsigned C = 0; C < 3; ++C)
			{
				Bgr[I * 3 + C] = static_cast<std::byte>((I * 17 + C * 71) % 256);
				Bgra[I * 4 + C] = Bgr[I * 3 + C];
			}
			Bgra[I * 4 + 3] = std::byte{ 0 };
			Premultiplied[I * 4] = std::byte{ 23 };
			Premultiplied[I * 4 + 1] = std::byte{ 67 };
			Premultiplied[I * 4 + 2] = std::byte{ 113 };
			Premultiplied[I * 4 + 3] = std::byte{ 127 };
		}
		std::vector<TImageEntry> Entries;
		Entries.push_back(Entry(Bytes(DclTests::PngFixtures::Rgba)));
		Entries.emplace_back(TColorIconView{ 16, 16, TImagePixelFormat::Bgr24, Bgr, And });
		Entries.emplace_back(TColorIconView{ 16, 16, TImagePixelFormat::Bgra32, Bgra, And });
		for (unsigned I = 0; I < 256; ++I)
			Bgra[I * 4 + 3] = static_cast<std::byte>(I);
		Entries.emplace_back(TColorIconView{ 16, 16, TImagePixelFormat::Bgra32, Bgra, And });
		Entries.emplace_back(TMonochromeIconView{ 16, 16, And, Xor });
		Entries.emplace_back(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Bgr, std::nullopt });
		Entries.emplace_back(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Opaque, Bgr, std::span<const std::byte>(And) });
		Entries.emplace_back(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, Bgra, std::span<const std::byte>(And) });
		Entries.emplace_back(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Premultiplied, Premultiplied, std::span<const std::byte>(And) });
		return DclTests::SingleVariantImages(Entries);
	}

	inline Dcl::TImageCollection VariantCollection()
	{
		using namespace Dcl;
		const std::vector<std::byte> Small(8 * 8 * 3, std::byte{ 137 });
		std::vector<std::byte> Large(32 * 32 * 4);
		for (std::size_t I = 0; I < Large.size(); I += 4)
		{
			Large[I] = std::byte{ 31 };
			Large[I + 1] = std::byte{ 17 };
			Large[I + 2] = std::byte{ 5 };
			Large[I + 3] = std::byte{ 127 };
		}
		const std::array Sources{ Entry(Bytes(DclTests::PngFixtures::Rgba)),
			TImageEntry(TBitmapImageView{ 32, 32, TBitmapAlphaMode::Premultiplied, Large, {} }),
			TImageEntry(TBitmapImageView{ 8, 8, TBitmapAlphaMode::Opaque, Small, {} }) };
		const auto Existing = Collection();
		return TImageCollection(std::array{ TImageAsset(Sources), Existing.GetAsset(1), Existing.GetAsset(2) });
	}

	inline Dcl::TFormClassCatalog Catalog()
	{
		const std::array Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TPanel::StaticClass(),
			&Dcl::TButton::StaticClass(), &Dcl::TLabel::StaticClass(), &Dcl::TTextEdit::StaticClass(), &Dcl::TComboBox::StaticClass(),
			&Dcl::TListBox::StaticClass(), &Dcl::TActionList::StaticClass(), &Dcl::TAction::StaticClass(), &Dcl::TMainMenu::StaticClass(),
			&Dcl::TMenuItem::StaticClass(), &Dcl::TImageList::StaticClass(), &Dcl::TToolBar::StaticClass(), &Dcl::TToolBarButton::StaticClass() };
		return Dcl::TFormClassCatalog(Types);
	}

	inline Dcl::TFormDocument Document()
	{
		Dcl::TFormDocument Result;
		auto& D = Result.GetData();
		D.Root = Root;
		auto& F = D.Nodes.emplace_back();
		F.Id = Root;
		F.Class = "TForm";
		F.Name = "ImageForm";
		F.HasParent = true;
		F.Components = { Images, Actions };
		F.Properties.emplace_back("ActionList", Dcl::TDocumentReference(Actions));
		auto& I = D.Nodes.emplace_back();
		I.Id = Images;
		I.Class = "TImageList";
		I.Name = "Images";
		I.Properties.emplace_back("Images", Collection());
		auto& L = D.Nodes.emplace_back();
		L.Id = Actions;
		L.Class = "TActionList";
		L.Name = "Actions";
		L.Components = { First, Second };
		L.Properties.emplace_back("Images", Dcl::TDocumentReference(Images));
		auto& A = D.Nodes.emplace_back();
		A.Id = First;
		A.Class = "TAction";
		A.Name = "FirstAction";
		A.Properties.emplace_back("ImageIndex", std::int64_t{ 2 });
		auto& B = D.Nodes.emplace_back();
		B.Id = Second;
		B.Class = "TAction";
		B.Name = "SecondAction";
		B.Properties.emplace_back("ImageIndex", std::int64_t{ 0 });
		D.ZOrder.emplace_back(Root);
		return Result;
	}
}
